#pragma once

#include "CoreMinimal.h"
#include "FGRemoteCallObject.h"
#include "SDBDrawbridgeRCO.generated.h"

class ASDBBuildableDrawbridgeBase;

/**
 * Per-player Remote Call Object forwarding client Vehicle Drawbridge Control Panel
 * commands (mode selection & live road direction reversal) to the authoritative server.
 */
UCLASS()
class SATISFACTORYDRAWBRIDGE_API USDBDrawbridgeRCO : public UFGRemoteCallObject
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(Server, Reliable)
	void Server_SetDrawbridgeMode(ASDBBuildableDrawbridgeBase* Bridge, uint8 NewModeRaw);

	UFUNCTION(Server, Reliable)
	void Server_ReverseRoadDirection(ASDBBuildableDrawbridgeBase* Bridge);

	UPROPERTY(Replicated, Meta = (NoAutoJson))
	bool mForceNetField_USDBDrawbridgeRCO = false;
};
