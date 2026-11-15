// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "OnlineSessionSettings.h"
#include "LobbyListDataObject.generated.h"

/**
 * 
 */
UCLASS(Blueprintable)
class MULTIPLAYERSESSIONSMENUSYSTEM_API ULobbyListDataObject : public UObject
{
	GENERATED_BODY()
public:
	UPROPERTY(BlueprintReadWrite)
		FString LobbyName;	//大厅名称

	UPROPERTY(BlueprintReadWrite)
		FString GameMode;		//私人还是公共

	UPROPERTY(BlueprintReadWrite)
		FString PlayerCount;  //人数

	UPROPERTY(BlueprintReadWrite)
		FString MapName;      //地图

	UPROPERTY(BlueprintReadWrite)
		int32 Ping;         //延迟

	UPROPERTY(BlueprintReadWrite)
		FString SessionId;		//会话ID

	// 保存原始搜索结果，用于JoinSession
	FOnlineSessionSearchResult SearchResult;
};
