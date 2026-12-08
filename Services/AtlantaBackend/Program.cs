using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using Microsoft.AspNetCore.RateLimiting;
using Npgsql;

namespace AtlantaBackend;

internal static partial class Program
{
    private const long MaximumBalance = 2_000_000_000;
    private static readonly Regex AccountIdPattern = new("^[A-Za-z0-9._:-]{1,128}$", RegexOptions.CultureInvariant | RegexOptions.Compiled);

    public static async Task Main(string[] args)
    {
        var builder = WebApplication.CreateBuilder(args);
        var connectionString = builder.Configuration.GetConnectionString("Atlanta");
        var serviceToken = builder.Configuration["AtlantaBackend:ServiceToken"] ?? string.Empty;
        if (string.IsNullOrWhiteSpace(connectionString))
        {
            throw new InvalidOperationException("ConnectionStrings:Atlanta must be configured through the environment.");
        }
        if (Encoding.UTF8.GetByteCount(serviceToken) < 32)
        {
            throw new InvalidOperationException("AtlantaBackend:ServiceToken must be a high-entropy secret of at least 32 bytes.");
        }

        var expectedTokenDigest = SHA256.HashData(Encoding.UTF8.GetBytes(serviceToken));
        builder.WebHost.ConfigureKestrel(options => options.Limits.MaxRequestBodySize = 64 * 1024);
        builder.Services.AddSingleton<NpgsqlDataSource>(_ => NpgsqlDataSource.Create(connectionString));
        builder.Services.AddSingleton<ProfileStore>();
        builder.Services.AddRateLimiter(options => options.AddFixedWindowLimiter("api", limiter =>
        {
            limiter.PermitLimit = 600;
            limiter.Window = TimeSpan.FromMinutes(1);
            limiter.QueueLimit = 0;
            limiter.AutoReplenishment = true;
        }));

        var app = builder.Build();
        app.UseRateLimiter();
        app.Use(async (context, next) =>
        {
            if (!app.Environment.IsDevelopment() && !context.Request.Path.StartsWithSegments("/health") && !context.Request.IsHttps)
            {
                context.Response.StatusCode = StatusCodes.Status400BadRequest;
                return;
            }

            if (!context.Request.Path.StartsWithSegments("/internal/v1"))
            {
                await next();
                return;
            }

            var authorization = context.Request.Headers.Authorization.ToString();
            if (!authorization.StartsWith("Bearer ", StringComparison.OrdinalIgnoreCase))
            {
                context.Response.StatusCode = StatusCodes.Status401Unauthorized;
                return;
            }

            var suppliedDigest = SHA256.HashData(Encoding.UTF8.GetBytes(authorization[7..].Trim()));
            if (!CryptographicOperations.FixedTimeEquals(expectedTokenDigest, suppliedDigest))
            {
                context.Response.StatusCode = StatusCodes.Status401Unauthorized;
                return;
            }

            await next();
        });

        app.MapGet("/health/ready", async (ProfileStore profileStore, CancellationToken cancellationToken) =>
        {
            try
            {
                return await profileStore.IsReadyAsync(cancellationToken)
                    ? (IResult)Results.Ok(new { status = "ready" })
                    : Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
            }
            catch (NpgsqlException)
            {
                return Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
            }
        });

        var profiles = app.MapGroup("/internal/v1/profiles").RequireRateLimiting("api");
        profiles.MapGet("/{accountId}", async (string accountId, ProfileStore profileStore, ILogger<ProfileStore> logger, CancellationToken cancellationToken) =>
        {
            if (!IsValidAccountId(accountId))
            {
                return Results.BadRequest();
            }

            try
            {
                var storedProfile = await profileStore.LoadAsync(accountId, cancellationToken);
                return storedProfile is null ? (IResult)Results.NotFound() : Results.Ok(storedProfile);
            }
            catch (Exception exception) when (exception is NpgsqlException or TimeoutException or InvalidDataException)
            {
                logger.LogError(exception, "Profile load failed for a validated account ID.");
                return Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
            }
        });

        profiles.MapPut("/{accountId}", async (string accountId, SaveProfileRequest request, ProfileStore profileStore,
            ILogger<ProfileStore> logger, CancellationToken cancellationToken) =>
        {
            if (!IsValidAccountId(accountId) || request.ExpectedRevision < 0 || request.ExpectedRevision > long.MaxValue ||
                Math.Truncate(request.ExpectedRevision) != request.ExpectedRevision || request.Profile is null || !IsValidProfile(request.Profile))
            {
                return Results.BadRequest();
            }

            try
            {
                var revision = await profileStore.SaveAsync(accountId, (long)request.ExpectedRevision, request.Profile, cancellationToken);
                return revision is null
                    ? (IResult)Results.Conflict(new { error = "profile_revision_conflict" })
                    : Results.Ok(new { accountId, revision });
            }
            catch (Exception exception) when (exception is NpgsqlException or TimeoutException)
            {
                logger.LogError(exception, "Profile save failed for a validated account ID.");
                return Results.StatusCode(StatusCodes.Status503ServiceUnavailable);
            }
        });

        await app.RunAsync();
    }

    private static bool IsValidAccountId(string accountId) => AccountIdPattern.IsMatch(accountId);

    private static bool HasProfileIdentifier(string? identifier) =>
        !string.IsNullOrWhiteSpace(identifier) && !identifier.Equals("None", StringComparison.OrdinalIgnoreCase);

    private static bool IsValidProfile(PlayerProfileDocument profile)
    {
        if (profile.SchemaVersion != 1 || profile.Cash is < 0 or > MaximumBalance ||
            profile.BankBalance is < 0 or > MaximumBalance || profile.CriminalReputation < 0 ||
            profile.WantedLevel > 5 || profile.Inventory is null || profile.VehicleIds is null ||
            profile.PropertyIds is null || profile.ClothingIds is null || profile.Inventory.Length > 256 ||
            profile.VehicleIds.Length > 256 || profile.PropertyIds.Length > 256 || profile.ClothingIds.Length > 256 ||
            profile.LastCriminalContractCompletionUtc is < 0 or > 4_102_444_800L ||
            (HasProfileIdentifier(profile.ActiveCriminalContractId) && !IsValidItemId(profile.ActiveCriminalContractId)) ||
            (HasProfileIdentifier(profile.ActiveCriminalContrabandItemId) && !IsValidItemId(profile.ActiveCriminalContrabandItemId)) ||
            (HasProfileIdentifier(profile.ActiveCriminalContractId) != HasProfileIdentifier(profile.ActiveCriminalContrabandItemId)))
        {
            return false;
        }

        var inventoryIds = new HashSet<string>(StringComparer.Ordinal);
        foreach (var stack in profile.Inventory)
        {
            if (stack is null || !IsValidItemId(stack.ItemId) || stack.Quantity is < 1 or > 999 || !inventoryIds.Add(stack.ItemId))
            {
                return false;
            }
        }

        if (HasProfileIdentifier(profile.ActiveCriminalContractId) &&
            !profile.Inventory.Any(stack => string.Equals(stack.ItemId, profile.ActiveCriminalContrabandItemId, StringComparison.Ordinal)))
        {
            return false;
        }

        return AreUniqueValidIds(profile.VehicleIds) && AreUniqueValidIds(profile.PropertyIds) && AreUniqueValidIds(profile.ClothingIds);
    }

    private static bool AreUniqueValidIds(IEnumerable<string> itemIds)
    {
        var seenIds = new HashSet<string>(StringComparer.Ordinal);
        return itemIds.All(itemId => IsValidItemId(itemId) && seenIds.Add(itemId));
    }

    private static bool IsValidItemId(string? itemId) =>
        itemId is { Length: > 0 and <= 64 } && itemId.All(character => char.IsAsciiLetterOrDigit(character) || character is '_' or '-' or '.');
}
