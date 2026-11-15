// Copyright Epic Games, Inc. All Rights Reserved.

#include "MenuSystemCharacterGameMode.h"
#include "MenuSystemCharacterCharacter.h"
#include "UObject/ConstructorHelpers.h"

AMenuSystemCharacterGameMode::AMenuSystemCharacterGameMode()
{
	// set default pawn class to our Blueprinted character
	static ConstructorHelpers::FClassFinder<APawn> PlayerPawnBPClass(TEXT("/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter"));
	if (PlayerPawnBPClass.Class != NULL)
	{
		DefaultPawnClass = PlayerPawnBPClass.Class;
	}
}
