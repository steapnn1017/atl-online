CREATE TABLE IF NOT EXISTS player_profiles
(
    account_id text PRIMARY KEY,
    revision bigint NOT NULL CHECK (revision > 0),
    profile jsonb NOT NULL CHECK (jsonb_typeof(profile) = 'object'),
    updated_at timestamptz NOT NULL DEFAULT now()
);
