using System.Text.Json;
using Npgsql;
using NpgsqlTypes;

namespace AtlantaBackend;

public sealed class ProfileStore(NpgsqlDataSource dataSource)
{
    private static readonly JsonSerializerOptions JsonOptions = new(JsonSerializerDefaults.Web);

    public async Task<bool> IsReadyAsync(CancellationToken cancellationToken)
    {
        await using var connection = await dataSource.OpenConnectionAsync(cancellationToken);
        await using var command = new NpgsqlCommand("SELECT 1", connection);
        return (int?)await command.ExecuteScalarAsync(cancellationToken) == 1;
    }

    public async Task<StoredPlayerProfile?> LoadAsync(string accountId, CancellationToken cancellationToken)
    {
        const string sql = """
            SELECT revision, profile::text
            FROM player_profiles
            WHERE account_id = @account_id;
            """;

        await using var connection = await dataSource.OpenConnectionAsync(cancellationToken);
        await using var command = new NpgsqlCommand(sql, connection);
        command.Parameters.AddWithValue("account_id", NpgsqlDbType.Text, accountId);
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        if (!await reader.ReadAsync(cancellationToken))
        {
            return null;
        }

        var profile = JsonSerializer.Deserialize<PlayerProfileDocument>(reader.GetString(1), JsonOptions);
        if (profile is null)
        {
            throw new InvalidDataException("Stored profile JSON was empty or invalid.");
        }

        return new StoredPlayerProfile(accountId, reader.GetInt64(0), profile);
    }

    public async Task<long?> SaveAsync(string accountId, long expectedRevision, PlayerProfileDocument profile, CancellationToken cancellationToken)
    {
        const string sql = """
            INSERT INTO player_profiles (account_id, revision, profile, updated_at)
            SELECT @account_id, 1, @profile, now()
            WHERE @expected_revision = 0
            ON CONFLICT (account_id) DO UPDATE
                SET revision = player_profiles.revision + 1,
                    profile = EXCLUDED.profile,
                    updated_at = now()
                WHERE player_profiles.revision = @expected_revision
            RETURNING revision;
            """;

        var json = JsonSerializer.Serialize(profile, JsonOptions);
        await using var connection = await dataSource.OpenConnectionAsync(cancellationToken);
        await using var command = new NpgsqlCommand(sql, connection);
        command.Parameters.AddWithValue("account_id", NpgsqlDbType.Text, accountId);
        command.Parameters.AddWithValue("profile", NpgsqlDbType.Jsonb, json);
        command.Parameters.AddWithValue("expected_revision", NpgsqlDbType.Bigint, expectedRevision);
        await using var reader = await command.ExecuteReaderAsync(cancellationToken);
        return await reader.ReadAsync(cancellationToken) ? reader.GetInt64(0) : null;
    }
}
