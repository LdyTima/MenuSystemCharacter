// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/ListView.h"
#include "Components/EditableTextBox.h"
#include "Components/ComboBoxString.h"
#include "Components/TextBlock.h"
#include "MultiplayerSessionsSubsystem.h"
#include "LobbyListDataObject.h"
#include "Menu.generated.h"

/**
 * 
 */
UCLASS()
class MULTIPLAYERSESSIONSMENUSYSTEM_API UMenu : public UUserWidget
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable)
	void MenuSetup(int32 NumberOfPublicConnections = 4, FString TypeOfMatch = FString(TEXT("FreeForAll")), FString LobbyPath = FString(TEXT("/Game/ThirdPerson/Maps/Lobby")));

	UFUNCTION(BlueprintCallable)
	void OnLobbyListViewSelectionChanged(UObject* SelectedItem);	// ListView选择变更回调

	UFUNCTION(BlueprintCallable)
	void OnLobbyItemIsHoveredChanged(UObject* Item, bool bIsHovered);

	UFUNCTION(BlueprintCallable)
	void RefreshTextBlock_LobbyID();	// --- 统一刷新UI文本 ---
	UFUNCTION(BlueprintCallable)
	void RefreshListView_Lobby();	// --- 统一刷新UI文本 ---


protected:
	// 控件准备完成后绑定按钮
	virtual bool Initialize() override;
	virtual void OnLevelRemovedFromWorld(ULevel* InLevel, UWorld* InWorld) override;
	
	// 监听网络断开
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

//====================================================================================
//						多人在线SubSystem子系统自定义委托代理的回调函数
//====================================================================================
	UFUNCTION()
	void OnCreateSession(bool bWasSuccessful);
	void OnFindSession(const TArray<FOnlineSessionSearchResult>& SessionResults, bool bWasSuccessful);
	void OnJoinSession(EOnJoinSessionCompleteResult::Type Result);
	UFUNCTION()
	void OnDestroySession(bool bWasSuccessful);
	UFUNCTION()
	void OnStartSession(bool bWasSuccessful);

	// 网络错误回调
	void HandleNetworkFailure(UWorld* World, class UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);
	
	// 定时器句柄
	FTimerHandle RetrySearchTimerHandle;

	// 辅助函数：延迟重试搜索
	void RetrySearch();


private:
//============================================================
//						变量定义
//============================================================
	void MenuTearDown();
	// 多人会话子系统
	UMultiplayerSessionsSubsystem* MultiplayerSessionsSubsystem;
	int32 NumPublicConnect{ 4 };
	FString MatchType{ TEXT("FreeForAll") };
	FString PathToLoby{ TEXT("/Game/ThirdPerson/Maps/Lobby") };

//============================================================
//				创建大厅界面的控件与功能
//============================================================
	//  --- 定义变量 ---
	int32 CurrentPlayerCount = 4;	//当前玩家人数
	const int32 MinPlayer = 2;		//最少玩家人数
	const int32 MaxPlayer = 8;		//最大玩家人数
	int32 CurrentScore = 4000;		//当前分数
	const int32 MinScore = 1000;	//最低分数
	const int32 ScoreStep = 1000;	//每次分数增减步长
	int32 CurrentTimeIndex = 1;		// 数组下标记录 默认15分钟 900秒
	TArray<int32> TimeOptionList = { 600,900,1200,1500,1800 };	// 时长选项：10,15,20,25,30分钟，单位秒

	// ============ BindWidget UI控件 与蓝图WBP_Menu严格对应 ============
	//  --- 界面UI控件定义 ---
	UPROPERTY(meta = (BindWidget))
	class UEditableTextBox* TextBox_LobbyName; //创建大厅界面的大厅名称输入框
	UPROPERTY(meta = (BindWidget))
	class UComboBoxString* ComboBoxString_LobbyType; //创建大厅界面的模式下拉选择
	UPROPERTY(meta = (BindWidget))
	class UTextBlock* TextBlock_PlayerNum;	//创建大厅界面的玩家人数
	UPROPERTY(meta = (BindWidget))
	class UTextBlock* TextBlock_MatchTime;	//创建大厅界面的对局时长
	UPROPERTY(meta = (BindWidget))
	class UTextBlock* TextBlock_ScoreNum;	//创建大厅界面的大厅拆家分数
	UPROPERTY(meta = (BindWidget))
	class UComboBoxString* ComboBoxString_Map; //创建大厅界面的地图选择

	// --- 界面UI按钮定义 ---
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_PlayerPlus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_PlayerMinus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_TimePlus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_TimeMinus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_ScorePlus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_ScoreMinus;
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_Create;	//创建大厅界面的创建按钮

	// --- 绑定与回调函数定义 ---
	UFUNCTION()
	void OnPlayerPlusClicked();
	UFUNCTION()
	void OnPlayerMinusClicked();
	UFUNCTION()
	void OnTimePlusClicked();
	UFUNCTION()
	void OnTimeMinusClicked();
	UFUNCTION()
	void OnScorePlusClicked();
	UFUNCTION()
	void OnScoreMinusClicked();
	UFUNCTION()
	void OnCreateSessionClicked();

	// --- 统一刷新UI文本 ---
	void RefreshConfigUI();


//============================================================
//				加入大厅界面的控件与功能
//============================================================
 
		//  --- 定义变量 ---
	UPROPERTY()
	ULobbyListDataObject* SelectedLobbyData = nullptr;	//存选中的房间数据
	bool bUserClickJoin = false; // 标记：是否是用户手动点击加入按钮

	//  --- 界面UI控件定义 ---
	UPROPERTY(meta = (BindWidget))
	class UListView* ListView_Lobby; //加入大厅界面的大厅列表ListView
	UPROPERTY(meta = (BindWidget))
	class UTextBlock* TextBlock_LobbyID; //加入大厅界面的左下角大厅ID显示

	// --- 界面UI按钮定义 ---
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_Refresh;	// 加入大厅界面的刷新列表按钮
	UPROPERTY(meta = (BindWidget))
	class UButton* Button_Join;		//加入大厅界面的加入按钮


	// --- 绑定与回调函数定义 ---

	UFUNCTION()
	void OnRefreshLobbyListClicked();	// 点击刷新大厅
	UFUNCTION()
	void OnJoinSessionClicked();	// 点击加入大厅




	//=====新增测试按钮=====
	UPROPERTY(meta = (BindWidget))
		class UButton* Button_test;
	UFUNCTION()
		void OnTestAddDummyLobbyClicked();
};