#include "Online/AtlantaBackendSubsystem.h"

#include "AtlantaEconomyPlayerState.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/PlatformMisc.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	constexpr float BackendRequestTimeoutSeconds = 8.f;
}

bool UAtlantaBackendSubsystem::GetServerConfiguration(FString& OutBaseUrl, FString& OutServiceToken) const
{
	OutBaseUrl = FPlatformMisc::GetEnvironmentVariable(TEXT("ATLANTA_BACKEND_URL"));
	OutServiceToken = FPlatformMisc::GetEnvironmentVariable(TEXT("ATLANTA_BACKEND_SERVICE_TOKEN"));
	OutBaseUrl.TrimStartAndEndInline();
	if (OutBaseUrl.EndsWith(TEXT("/")))
	{
		OutBaseUrl.LeftChopInline(1);
	}
	if (OutServiceToken.Len() < 32 || OutBaseUrl.IsEmpty())
	{
		return false;
	}
	if (OutBaseUrl.StartsWith(TEXT("https://"), ESearchCase::IgnoreCase))
	{
		return true;
	}

#if !UE_BUILD_SHIPPING
	const bool bAllowLocalHttp = FPlatformMisc::GetEnvironmentVariable(TEXT("ATLANTA_BACKEND_ALLOW_HTTP_DEV")) == TEXT("1");
	const bool bLoopback = OutBaseUrl.StartsWith(TEXT("http://127.0.0.1:"), ESearchCase::IgnoreCase) ||
		OutBaseUrl.StartsWith(TEXT("http://localhost:"), ESearchCase::IgnoreCase);
	return bAllowLocalHttp && bLoopback;
#else
	return false;
#endif
}

bool UAtlantaBackendSubsystem::IsValidAccountId(const FString& AccountId) const
{
	if (AccountId.IsEmpty() || AccountId.Len() > 128)
	{
		return false;
	}
	for (const TCHAR Character : AccountId)
	{
		const bool bAllowed = (Character >= TEXT('A') && Character <= TEXT('Z')) || (Character >= TEXT('a') && Character <= TEXT('z')) || (Character >= TEXT('0') && Character <= TEXT('9')) || Character == TEXT('_') || Character == TEXT('-') || Character == TEXT('.') || Character == TEXT(':');
		if (!bAllowed)
		{
			return false;
		}
	}
	return true;
}

void UAtlantaBackendSubsystem::LoadPlayerProfile(AAtlantaEconomyPlayerState* PlayerState)
{
	UWorld* CurrentWorld = GetWorld();
	if (!IsValid(PlayerState) || !PlayerState->HasAuthority() || !CurrentWorld || CurrentWorld->GetNetMode() == NM_Client)
	{
		return;
	}

	const FString AccountId = PlayerState->GetUniqueId().ToString();
	FString BackendUrl;
	FString ServiceToken;
	if (!IsValidAccountId(AccountId) || !GetServerConfiguration(BackendUrl, ServiceToken))
	{
		UE_LOG(LogTemp, Warning, TEXT("Persistent profile load skipped: no valid online account ID or backend server configuration."));
		return;
	}
	if (!PlayerState->BeginPersistentLoad(AccountId))
	{
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(BackendUrl + TEXT("/internal/v1/profiles/") + FGenericPlatformHttp::UrlEncode(AccountId));
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + ServiceToken);
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));
	Request->SetTimeout(BackendRequestTimeoutSeconds);
	const TWeakObjectPtr<AAtlantaEconomyPlayerState> WeakState(PlayerState);
	Request->OnProcessRequestComplete().BindLambda([WeakState, AccountId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
	{
		AAtlantaEconomyPlayerState* CurrentState = WeakState.Get();
		if (!CurrentState || !CurrentState->HasAuthority())
		{
			return;
		}
		if (!bConnectedSuccessfully || !Response.IsValid())
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Warning, TEXT("Persistent profile load failed: backend unavailable."));
			return;
		}
		if (Response->GetResponseCode() == 404)
		{
			CurrentState->MarkNewPersistentAccount(AccountId);
			UE_LOG(LogTemp, Log, TEXT("No saved profile found; a new server-owned profile is ready."));
			return;
		}
		if (Response->GetResponseCode() != 200)
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Warning, TEXT("Persistent profile load rejected by backend (HTTP %d)."), Response->GetResponseCode());
			return;
		}

		TSharedPtr<FJsonObject> RootObject;
		const TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (!FJsonSerializer::Deserialize(JsonReader, RootObject) || !RootObject.IsValid())
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Error, TEXT("Persistent profile response was invalid JSON."));
			return;
		}

		const TSharedPtr<FJsonObject>* ProfileObject = nullptr;
		if (!RootObject->TryGetObjectField(TEXT("profile"), ProfileObject) || !ProfileObject || !ProfileObject->IsValid())
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Error, TEXT("Persistent profile response has no profile document."));
			return;
		}

		FAtlantaPlayerProfileSnapshot Snapshot;
		double RevisionNumber = 0.0;
		if (!RootObject->TryGetNumberField(TEXT("revision"), RevisionNumber) || RevisionNumber < 1.0 || RevisionNumber > static_cast<double>(MAX_int64))
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Error, TEXT("Persistent profile response has an invalid revision."));
			return;
		}
		const int64 Revision = static_cast<int64>(RevisionNumber);
		if (!FJsonObjectConverter::JsonObjectToUStruct(ProfileObject->ToSharedRef(), FAtlantaPlayerProfileSnapshot::StaticStruct(), &Snapshot) ||
			!CurrentState->ApplyPersistenceSnapshot(Snapshot, Revision, AccountId))
		{
			CurrentState->FailPersistentLoad();
			UE_LOG(LogTemp, Error, TEXT("Persistent profile failed server-side validation; defaults were not saved over it."));
			return;
		}
		UE_LOG(LogTemp, Log, TEXT("Persistent profile loaded (revision %lld)."), Revision);
	});
	if (!Request->ProcessRequest())
	{
		PlayerState->FailPersistentLoad();
		UE_LOG(LogTemp, Warning, TEXT("Persistent profile request could not be started; economy remains locked for this online session."));
	}
}

void UAtlantaBackendSubsystem::SavePlayerProfile(AAtlantaEconomyPlayerState* PlayerState)
{
	UWorld* CurrentWorld = GetWorld();
	if (!IsValid(PlayerState) || !PlayerState->HasAuthority() || !CurrentWorld || CurrentWorld->GetNetMode() == NM_Client)
	{
		return;
	}

	FString BackendUrl;
	FString ServiceToken;
	if (!GetServerConfiguration(BackendUrl, ServiceToken) || !PlayerState->BeginPersistentSave())
	{
		return;
	}

	FAtlantaPlayerProfileSnapshot Snapshot;
	if (!PlayerState->CreatePersistenceSnapshot(Snapshot))
	{
		PlayerState->FailPersistentSave();
		return;
	}

	FString ProfileJson;
	if (!FJsonObjectConverter::UStructToJsonObjectString(FAtlantaPlayerProfileSnapshot::StaticStruct(), &Snapshot, ProfileJson))
	{
		PlayerState->FailPersistentSave();
		UE_LOG(LogTemp, Error, TEXT("Could not serialize the server-owned profile snapshot."));
		return;
	}

	TSharedPtr<FJsonObject> ProfileObject;
	const TSharedRef<TJsonReader<>> ProfileReader = TJsonReaderFactory<>::Create(ProfileJson);
	if (!FJsonSerializer::Deserialize(ProfileReader, ProfileObject) || !ProfileObject.IsValid())
	{
		PlayerState->FailPersistentSave();
		return;
	}

	TSharedPtr<FJsonObject> RequestObject = MakeShared<FJsonObject>();
	RequestObject->SetNumberField(TEXT("expectedRevision"), static_cast<double>(PlayerState->GetPersistenceRevision()));
	RequestObject->SetObjectField(TEXT("profile"), ProfileObject.ToSharedRef());
	FString RequestBody;
	const TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&RequestBody);
	if (!FJsonSerializer::Serialize(RequestObject.ToSharedRef(), JsonWriter))
	{
		PlayerState->FailPersistentSave();
		return;
	}

	const FString AccountId = PlayerState->GetPersistenceAccountId();
	if (!IsValidAccountId(AccountId))
	{
		PlayerState->FailPersistentSave();
		return;
	}

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(BackendUrl + TEXT("/internal/v1/profiles/") + FGenericPlatformHttp::UrlEncode(AccountId));
	Request->SetVerb(TEXT("PUT"));
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + ServiceToken);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(RequestBody);
	Request->SetTimeout(BackendRequestTimeoutSeconds);
	const TWeakObjectPtr<AAtlantaEconomyPlayerState> WeakState(PlayerState);
	Request->OnProcessRequestComplete().BindLambda([WeakState](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
	{
		AAtlantaEconomyPlayerState* CurrentState = WeakState.Get();
		if (!CurrentState || !CurrentState->HasAuthority())
		{
			return;
		}
		if (!bConnectedSuccessfully || !Response.IsValid() || Response->GetResponseCode() != 200)
		{
			CurrentState->FailPersistentSave();
			const int32 StatusCode = Response.IsValid() ? Response->GetResponseCode() : 0;
			UE_LOG(LogTemp, Warning, TEXT("Profile save did not complete (HTTP %d); the next scheduled save may retry."), StatusCode);
			return;
		}

		TSharedPtr<FJsonObject> ResultObject;
		const TSharedRef<TJsonReader<>> ResultReader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (!FJsonSerializer::Deserialize(ResultReader, ResultObject) || !ResultObject.IsValid())
		{
			CurrentState->FailPersistentSave();
			UE_LOG(LogTemp, Error, TEXT("Profile save response was invalid JSON."));
			return;
		}
		double RevisionNumber = 0.0;
		if (!ResultObject->TryGetNumberField(TEXT("revision"), RevisionNumber) || RevisionNumber < 1.0 || RevisionNumber > static_cast<double>(MAX_int64))
		{
			CurrentState->FailPersistentSave();
			UE_LOG(LogTemp, Error, TEXT("Profile save response has an invalid revision."));
			return;
		}
		CurrentState->CompletePersistentSave(static_cast<int64>(RevisionNumber));
	});
	if (!Request->ProcessRequest())
	{
		PlayerState->FailPersistentSave();
	}
}
