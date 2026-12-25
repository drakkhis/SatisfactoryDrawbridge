#include "SDBDrawbridgeRCO.h"

#include "Buildables/SDBBuildableDrawbridge.h"
#include "Net/UnrealNetwork.h"

void USDBDrawbridgeRCO::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(USDBDrawbridgeRCO, mForceNetField_USDBDrawbridgeRCO);
}

void USDBDrawbridgeRCO::Server_SetDrawbridgeMode_Implementation(
	ASDBBuildableDrawbridgeBase* Bridge,
	uint8 NewModeRaw)
{
	if (IsValid(Bridge) && !Bridge->IsActorBeingDestroyed())
	{
		Bridge->SetDrawbridgeModeAuthoritative(NewModeRaw, true);
	}
}

void USDBDrawbridgeRCO::Server_ReverseRoadDirection_Implementation(ASDBBuildableDrawbridgeBase* Bridge)
{
	if (IsValid(Bridge) && !Bridge->IsActorBeingDestroyed())
	{
		Bridge->ReverseRoadDirectionAuthoritative(true);
	}
}
