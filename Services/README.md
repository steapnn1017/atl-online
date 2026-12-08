# Atlanta backend service

`AtlantaBackend` is a private ASP.NET Core service for server-owned player profile snapshots.
Only game servers call `/internal/v1/profiles`; game clients never receive the service token and
never connect to PostgreSQL. The API validates account IDs and profile bounds, authenticates the
server with a 256-bit bearer secret, uses parameterized SQL, and rejects stale writes with an
optimistic revision check.

The service targets .NET 10 LTS and uses the Npgsql ADO.NET provider (one package) for PostgreSQL.
Direct Npgsql keeps this small persistence boundary explicit without adding an ORM or another
service. .NET 10 is supported through November 2028; update the target and package together when
moving to a newer LTS.

## Local development

Requirements: .NET 10 SDK, Docker Compose, and a random database password plus service token in
the shell or an ignored `.env` file. Copy `.env.example` to `.env`, replace both sample values,
then run:

```powershell
docker compose up --build
```

The API is reachable at `http://127.0.0.1:8085` in Development. PostgreSQL has no host-published
port. The API requires a `Bearer` token even in Development. The Compose file and its database
role are for local development only.

Build without Docker:

```powershell
dotnet build Services/AtlantaBackend/AtlantaBackend.csproj --configuration Release
```

## API contract

- `GET /health/ready` returns only `ready` or HTTP 503; it does not expose database details.
- `GET /internal/v1/profiles/{accountId}` returns the profile and its revision or 404.
- `PUT /internal/v1/profiles/{accountId}` creates at expected revision `0`, or updates only when
  `expectedRevision` matches. A stale write returns 409 and never overwrites newer data.
- The persisted schema starts at version 1. Balances, wanted level, reputation, stack sizes, IDs,
  duplicate entries and collection sizes are bounded before storage. Active criminal contract ID,
  its required contraband item and the last completion UTC timestamp are stored in the same profile;
  missing fields in older profile JSON use empty/zero defaults.

Set these variables on the **game server process only**:

- `ATLANTA_BACKEND_URL` — HTTPS base URL in Shipping; Development permits HTTP only when
  `ATLANTA_BACKEND_ALLOW_HTTP_DEV=1` and the URL is loopback.
- `ATLANTA_BACKEND_SERVICE_TOKEN` — at least 32 cryptographically random bytes; rotate per
  environment and keep it in the server's secret store.

The service itself reads `ConnectionStrings__Atlanta` and `AtlantaBackend__ServiceToken` from its
environment. In production, run Kestrel with TLS or behind a trusted TLS-terminating deployment
that preserves HTTPS correctly. Do not publish PostgreSQL or the internal profile API to the
public Internet. Use a least-privilege database role in production; the Compose role is privileged
for disposable local development only. Require PostgreSQL TLS with certificate verification in production
(for Npgsql, configure `SSL Mode=VerifyFull` and the trusted `Root Certificate` path). Keep that
certificate in the deployment secret/configuration store, not in this repository.

## Unreal integration status

The game server calls this API on player login, every 60 seconds and on logout. It reads the
player's ID from Unreal's active Online Subsystem. When that ID and server configuration are
available, the economy is locked until load succeeds, and is locked again if persistence writes
fail; this prevents new money changes from silently diverging from the stored revision. If no
online ID or backend is configured, local development uses session-only data and no API call is
made.

EOS is not enabled or configured yet. A stable EOS Product User ID requires the game's EOS
product/client configuration in Epic Developer Portal and a Windows runtime test. Until then,
the Online Subsystem may have no persistent identity, so this code does not claim EOS login or
cross-session player identity is working.
