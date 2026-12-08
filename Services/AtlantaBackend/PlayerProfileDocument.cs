namespace AtlantaBackend;

public sealed record InventoryStack(string ItemId, int Quantity);

/// <summary>
/// Persisted server snapshot. This DTO is accepted only from authenticated game servers,
/// never from game clients. New fields require a deliberate schema/version migration.
/// </summary>
public sealed record PlayerProfileDocument
{
    public int SchemaVersion { get; init; } = 1;
    public long Cash { get; init; }
    public long BankBalance { get; init; }
    public int CriminalReputation { get; init; }
    public byte WantedLevel { get; init; }
    public InventoryStack[] Inventory { get; init; } = [];
    public string[] VehicleIds { get; init; } = [];
    public string[] PropertyIds { get; init; } = [];
    public string[] ClothingIds { get; init; } = [];
    public string ActiveCriminalContractId { get; init; } = string.Empty;
    public string ActiveCriminalContrabandItemId { get; init; } = string.Empty;
    public long LastCriminalContractCompletionUtc { get; init; }
}

public sealed record SaveProfileRequest(double ExpectedRevision, PlayerProfileDocument? Profile);
public sealed record StoredPlayerProfile(string AccountId, long Revision, PlayerProfileDocument Profile);
