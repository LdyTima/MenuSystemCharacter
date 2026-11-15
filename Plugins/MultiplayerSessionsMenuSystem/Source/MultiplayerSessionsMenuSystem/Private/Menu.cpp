// Fill out your copyright notice in the Description page of Project Settings.


#include "Menu.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "Engine/Engine.h" // GEngine 头文件
#include "LobbyListDataObject.h"
#include "Misc/Base64.h" // 引入 Base64 头文件
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Engine/NetDriver.h" // 用于 ENetworkFailure


// 辅助函数：将 Base64 字符串解码为字节，再还原为正常的 FString 中文
static FString FromSteamSafeString(const FString& InStr)
{
	if (InStr.IsEmpty()) return InStr;
	TArray<uint8> Utf8Data;
	// 1. Base64 解码还原 UTF-8 字节
	if (FBase64::Decode(InStr, Utf8Data))
	{
		// 2. 将 UTF-8 字节转为 FString
		return FString(FUTF8ToTCHAR((const ANSICHAR*)Utf8Data.GetData(), Utf8Data.Num()));
	}
	// 如果解码失败（兼容旧数据），原样返回
	return InStr; 
}

void UMenu::MenuSetup(int32 NumberOfPublicConnections, FString TypeOfMatch, FString LobbyPath)
{
	NumPublicConnect = NumberOfPublicConnections;
	MatchType = TypeOfMatch;
	PathToLoby = FString::Printf(TEXT("%s?listen"), *LobbyPath);

	AddToViewport();
	SetVisibility(ESlateVisibility::Visible);
	bIsFocusable = true;

	// 获取GameInstance里的会话子系统
	UWorld* World = GetWorld();
	if (!World) return;

	APlayerController* PlayerControler = World->GetFirstPlayerController();
	if (PlayerControler)
	{
		FInputModeUIOnly InputModeData;
		InputModeData.SetWidgetToFocus(TakeWidget());
		InputModeData.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PlayerControler->SetInputMode(InputModeData);
		PlayerControler->SetShowMouseCursor(true);
	}

	// 获取会话子系统
	UGameInstance* GameInstance = GetGameInstance();
	if (GameInstance)
	{
		MultiplayerSessionsSubsystem = GameInstance->GetSubsystem<UMultiplayerSessionsSubsystem>();
	}

	if (MultiplayerSessionsSubsystem)
	{
		MultiplayerSessionsSubsystem->MultiplayerOnCreateSessionComplete.AddDynamic(this, &ThisClass::OnCreateSession);
		MultiplayerSessionsSubsystem->MultiplayerOnFindSessionComplete.AddUObject(this, &ThisClass::OnFindSession);
		MultiplayerSessionsSubsystem->MultiplayerOnJoinSessionComplete.AddUObject(this, &ThisClass::OnJoinSession);
		MultiplayerSessionsSubsystem->MultiplayerOnDestroySessionComplete.AddDynamic(this, &ThisClass::OnDestroySession);
		MultiplayerSessionsSubsystem->MultiplayerOnStartSessionComplete.AddDynamic(this, &ThisClass::OnStartSession);
	}

	SelectedLobbyData = nullptr;
	// --- 创建大厅界面UI刷新 ---
	RefreshConfigUI();

	// --- 加入大厅界面UI刷新 ---
	RefreshTextBlock_LobbyID();
	RefreshListView_Lobby();
}

bool UMenu::Initialize()
{
	if (!Super::Initialize()) return false;

	// --- 绑定创建大厅界面的按钮点击事件 ---
		// --- 玩家数量 +/- 按钮 ---
	if (Button_PlayerPlus)
		Button_PlayerPlus->OnClicked.AddDynamic(this, &UMenu::OnPlayerPlusClicked);
	if (Button_PlayerMinus)
		Button_PlayerMinus->OnClicked.AddDynamic(this, &UMenu::OnPlayerMinusClicked);
		// --- 对局时长 +/- 按钮 ---
	if (Button_TimePlus)
		Button_TimePlus->OnClicked.AddDynamic(this, &UMenu::OnTimePlusClicked);
	if (Button_TimeMinus)
		Button_TimeMinus->OnClicked.AddDynamic(this, &UMenu::OnTimeMinusClicked);
		// --- 拆家分数 +/- 按钮 ---
	if (Button_ScorePlus)
		Button_ScorePlus->OnClicked.AddDynamic(this, &UMenu::OnScorePlusClicked);
	if (Button_ScoreMinus)
		Button_ScoreMinus->OnClicked.AddDynamic(this, &UMenu::OnScoreMinusClicked);
		// --- 创建按钮 ---
	if (Button_Create)
		Button_Create->OnClicked.AddDynamic(this, &UMenu::OnCreateSessionClicked);


	// --- 绑定加入大厅界面的按钮点击事件 ---
		// --- 刷新按钮 ---
	if (Button_Refresh)
	{
		Button_Refresh->OnClicked.AddDynamic(this, &UMenu::OnRefreshLobbyListClicked);
	}
		// --- 加入按钮 ---
	if (Button_Join)
	{
		Button_Join->OnClicked.AddDynamic(this, &UMenu::OnJoinSessionClicked);
	}


	//==========新增：绑定Test按钮点击============
	if (Button_test)
	{
		Button_test->OnClicked.AddDynamic(this, &UMenu::OnTestAddDummyLobbyClicked);
	}


	return true;
}

void UMenu::NativeConstruct()
{
	Super::NativeConstruct();

	// 【修复】：绑定 GEngine 的全局网络失败委托，而不是 UNetConnection
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UMenu::HandleNetworkFailure);
	}
}

void UMenu::NativeDestruct()
{
	// 【修复】：解绑 GEngine 的全局网络失败委托
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
	}
	
	// 清理定时器
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(RetrySearchTimerHandle);
	}

	Super::NativeDestruct();
}

void UMenu::OnLevelRemovedFromWorld(ULevel* InLevel, UWorld* InWorld)
{
	MenuTearDown();
	Super::OnLevelRemovedFromWorld(InLevel, InWorld);
}

//====================================================================================
//						SubSystem子系统自定义委托代理的回调函数
//====================================================================================
void UMenu::OnCreateSession(bool bWasSuccessful)
{
	if (bWasSuccessful)
	{
		if (GEngine)
		{
			// 参数：-1永久不覆盖，显示3秒，蓝色，消息
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Green, TEXT("[Menu] Create Session successful"));
		}

		// Host创建会话完成，调用StartSession对外广播房间，Steam必须！
		if (MultiplayerSessionsSubsystem)
		{
			MultiplayerSessionsSubsystem->StartSession();
		}

		UWorld* World = GetWorld();
		if (World)
		{
			World->ServerTravel(PathToLoby);
		}
	}
	else
	{
		if (GEngine)
		{
			// 参数：-1永久不覆盖，显示3秒，蓝色，消息
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, TEXT("[Menu] Create Session failed"));
		}
		Button_Create->SetIsEnabled(true);
	}
}

void UMenu::OnFindSession(const TArray<FOnlineSessionSearchResult>& SessionResults, bool bWasSuccessful)
{
	if (MultiplayerSessionsSubsystem == nullptr || !ListView_Lobby)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 8, FColor::Red, TEXT("[OnFindSession] Subsystem or ListView is empty!"));
		return;
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Green, FString::Printf(TEXT("OnFindSession callback in! bWasSuccessful=%d, Number of rooms found:%d"), bWasSuccessful, SessionResults.Num()));

	if (!bWasSuccessful)
	{
		if (GEngine)
		{
			// 参数：-1永久不覆盖，显示3秒，蓝色，消息
			GEngine->AddOnScreenDebugMessage(-1, 15.f, FColor::Red, TEXT("[Menu] Search Lobby failed"));
		}
		return;
	}

	RefreshListView_Lobby(); // 先清空旧列表

	for (const auto Result : SessionResults)
	{
		FString LobbyName;
		Result.Session.SessionSettings.Get(FName("LobbyName"), LobbyName);
		LobbyName = FromSteamSafeString(LobbyName); // 【修改这里】

		FString GameModeValue;
		Result.Session.SessionSettings.Get(FName("MatchType"), GameModeValue);
		GameModeValue = FromSteamSafeString(GameModeValue); // 【修改这里】

		FString FMapName;
		Result.Session.SessionSettings.Get(FName("SelectedMap"), FMapName);
		FMapName = FromSteamSafeString(FMapName); // 【修改这里】

		FString SessionID = Result.Session.GetSessionIdStr();

		int32 OpenSlots = Result.Session.NumOpenPublicConnections; // NumOpenPublicConnections：空闲开放的连接槽位

		int32 FMaxPlayer = Result.Session.SessionSettings.NumPublicConnections;

		int32 JoinedPlayer = FMaxPlayer - OpenSlots; // 当前已经加入的玩家数量

		int32 PingMs = Result.PingInMs; // 延迟，单位毫秒



		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Green, FString::Printf(TEXT("Name=%s Mode=%s ID=%s PLayerNum：%d/%d Ping:%dms"), *LobbyName, *GameModeValue, *SessionID, JoinedPlayer, FMaxPlayer, PingMs));

		//构造ListView数据对象
		ULobbyListDataObject* LobbyObj = NewObject<ULobbyListDataObject>(this);
		LobbyObj->LobbyName = LobbyName;
		LobbyObj->GameMode = GameModeValue;
		LobbyObj->PlayerCount = FString::Printf(TEXT("%d/%d"), JoinedPlayer, FMaxPlayer);
		LobbyObj->MapName = FMapName;
		LobbyObj->Ping = PingMs;
		LobbyObj->SessionId = SessionID;						// 会话ID
		LobbyObj->SearchResult = Result;

		ListView_Lobby->AddItem(LobbyObj);
	}

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Green, FString::Printf(TEXT("ListView Num = %d"), ListView_Lobby->GetNumItems()));

	if (!bWasSuccessful || SessionResults.Num() == 0)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 8, FColor::Red, TEXT("[OnFindSession] No matched room found"));
		Button_Join->SetIsEnabled(true);
	}
}

void UMenu::OnJoinSession(EOnJoinSessionCompleteResult::Type Result)
{
	// 没有用户点击标记，直接返回，禁止自动跳转地图
	if (!bUserClickJoin)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5, FColor::Orange, TEXT("Refuse automatic joining, you need to manually click the join button!"));
		return;
	}

	IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get();
	if (Subsystem)
	{
		IOnlineSessionPtr SessionInterface = Subsystem->GetSessionInterface();
		if (SessionInterface.IsValid())
		{
			FString ConnectURL;
			if (SessionInterface->GetResolvedConnectString(NAME_GameSession, ConnectURL))
			{
				if (!ConnectURL.IsEmpty())
				{
					if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Green, FString::Printf(TEXT("Connect Address: %s"), *ConnectURL));
					APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController();
					if (PlayerController)
					{
						PlayerController->ClientTravel(ConnectURL, ETravelType::TRAVEL_Absolute);
					}
				}
			}
			else
			{
				if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Red, TEXT("GetResolvedConnectString FAILED"));
			}
		}
	}
	if (Result != EOnJoinSessionCompleteResult::Success)
	{
		Button_Join->SetIsEnabled(true);
	}

	//用完立刻重置标记
	bUserClickJoin = false;
}

void UMenu::OnDestroySession(bool bWasSuccessful)
{
	if (bWasSuccessful)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Green, TEXT("旧会话已清理，2秒后自动刷新列表..."));

		// 延迟 2 秒执行，给 Steam 服务器一点时间清理“幽灵房间”
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(RetrySearchTimerHandle, this, &UMenu::RetrySearch, 2.0f, false);
		}
	}
}

void UMenu::OnStartSession(bool bWasSuccessful)
{
}

void UMenu::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// 如果是失去连接（被踢出、房主退出等）
	if (FailureType == ENetworkFailure::ConnectionLost || FailureType == ENetworkFailure::PendingConnectionFailure)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red, TEXT("网络连接断开！正在清理大厅状态..."));

		// 主动清理本地卡死的会话状态
		if (MultiplayerSessionsSubsystem)
		{
			// 此时本地状态可能还认为是停留在旧会话中，强制销毁
			MultiplayerSessionsSubsystem->DestroySession(); 
		}
	}
}

void UMenu::RetrySearch()
{
	// 延迟时间到，自动点击一次刷新按钮的逻辑
	OnRefreshLobbyListClicked();
}

void UMenu::MenuTearDown()
{
	RemoveFromParent(); 
	UWorld* World = GetWorld();
	if (World)
	{
		APlayerController* PlayerControler = World->GetFirstPlayerController();
		if (PlayerControler)
		{
			FInputModeGameOnly InputModeData;
			PlayerControler->SetInputMode(InputModeData);
			PlayerControler->SetShowMouseCursor(false);
		}
	}
}



//============================================================
//				创建大厅界面的控件与功能
//============================================================
void UMenu::OnPlayerPlusClicked()
{
	if (CurrentPlayerCount < MaxPlayer)
	{
		CurrentPlayerCount++;
		RefreshConfigUI();
	}
}

void UMenu::OnPlayerMinusClicked()
{
	if (CurrentPlayerCount > MinPlayer)
	{
		CurrentPlayerCount--;
		RefreshConfigUI();
	}
}

void UMenu::OnTimePlusClicked()
{
	if (CurrentTimeIndex < TimeOptionList.Num() - 1)
	{
		CurrentTimeIndex++;
		RefreshConfigUI();
	}
}

void UMenu::OnTimeMinusClicked()
{
	if (CurrentTimeIndex > 0)
	{
		CurrentTimeIndex--;
		RefreshConfigUI();
	}
}

void UMenu::OnScorePlusClicked()
{
	CurrentScore += ScoreStep;
	RefreshConfigUI();
}

void UMenu::OnScoreMinusClicked()
{
	if (CurrentScore > MinScore)
	{
		CurrentScore -= ScoreStep;
		RefreshConfigUI();
	}
}

// --- 函数功能：点击【创建大厅界面的创建按钮】读取UI输入，调用子系统创建会话 ---
void UMenu::OnCreateSessionClicked()
{
	if (!MultiplayerSessionsSubsystem) return;

	FString InputLobbyName;
	if (TextBox_LobbyName)
	{
		InputLobbyName = TextBox_LobbyName->GetText().ToString();
	}

	FString SelectedGameMode;
	if (ComboBoxString_LobbyType)
	{
		SelectedGameMode = ComboBoxString_LobbyType->GetSelectedOption();
	}

	if (InputLobbyName.IsEmpty())
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5, FColor::Orange, TEXT("The hall name cannot be empty!"));
		return;
	}

	FString PlayerNum;
	if (TextBlock_PlayerNum)
	{
		PlayerNum = TextBlock_PlayerNum->GetText().ToString();
	}

	FString MatchTimeSeconds;
	if (TextBlock_MatchTime)
	{
		MatchTimeSeconds = TextBlock_MatchTime->GetText().ToString();
	}

	FString DestroyScore;
	if (TextBlock_ScoreNum)
	{
		DestroyScore = TextBlock_ScoreNum->GetText().ToString();
	}

	FString SelectedMap;
	if (ComboBoxString_Map)
	{
		SelectedMap = ComboBoxString_Map->GetSelectedOption();
	}

	if (InputLobbyName.IsEmpty())
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5, FColor::Orange, TEXT("The hall name cannot be empty!"));
		return;
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 8, FColor::Yellow,
			FString::Printf(TEXT("Create Lobby:LobbyName=%s GameMode=%s PlayerNum=%s MatchTimeSeconds=%s DestroyScore=%s SelectedMap=%s"), *InputLobbyName, *SelectedGameMode, *PlayerNum, *MatchTimeSeconds, *DestroyScore, *SelectedMap));
	}

	//把大厅名称、模式传递给子系统CreateSession
	MultiplayerSessionsSubsystem->CreateSession(CurrentPlayerCount, InputLobbyName, SelectedGameMode, PlayerNum, MatchTimeSeconds, DestroyScore, SelectedMap);
}

// --- 函数功能：刷新UI界面控件显示 ---
void UMenu::RefreshConfigUI()
{
	//玩家人数
	if (TextBlock_PlayerNum)
	{
		TextBlock_PlayerNum->SetText(FText::AsNumber(CurrentPlayerCount));
	}

	//时长 秒转 mm:ss，自动补零
	int32 TotalSec = TimeOptionList[CurrentTimeIndex];
	int32 Mins = TotalSec / 60;
	int32 Secs = TotalSec % 60;
	FString TimeStr = FString::Printf(TEXT("%02d:%02d"), Mins, Secs);
	if (TextBlock_MatchTime)
	{
		TextBlock_MatchTime->SetText(FText::FromString(TimeStr));
	}

	//分数
	if (TextBlock_ScoreNum)
	{
		TextBlock_ScoreNum->SetText(FText::AsNumber(CurrentScore));
	}
}

//============================================================
//				加入大厅界面的控件与功能
//============================================================
//==== 点击加入选中大厅，调用JoinSession ====
void UMenu::OnJoinSessionClicked()
{
	if (!MultiplayerSessionsSubsystem || !SelectedLobbyData)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5, FColor::Red, TEXT("Please select a hall from the list first!"));
		return;
	}
	bUserClickJoin = true; // 用户手动点击才置true
	MultiplayerSessionsSubsystem->JoinSession(SelectedLobbyData->SearchResult);
}



//==== 刷新大厅列表按钮，执行FindSessions搜索 ====
void UMenu::OnRefreshLobbyListClicked()
{
	if (!MultiplayerSessionsSubsystem) return;
	RefreshListView_Lobby();
	RefreshTextBlock_LobbyID();
	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 5, FColor::Yellow, TEXT("Start refreshing the lobby list"));
	MultiplayerSessionsSubsystem->FindSessions(100000);
}

//==== ListView选中项变更，更新左下角TextBlock_2720大厅ID ====
void UMenu::OnLobbyListViewSelectionChanged(UObject* SelectedItem)
{
	SelectedLobbyData = Cast<ULobbyListDataObject>(SelectedItem);
	if (SelectedLobbyData && TextBlock_LobbyID)
	{
		TextBlock_LobbyID->SetText(FText::FromString(FString::Printf(TEXT("%s"), *SelectedLobbyData->SessionId)));
	}
	else
	{
		RefreshTextBlock_LobbyID();
	}
}

//==== ListView 条目悬停状态改变，动态控制边框显隐 ====
void UMenu::OnLobbyItemIsHoveredChanged(UObject* Item, bool bIsHovered)
{
	if (!ListView_Lobby) return;

	// 通过数据对象 (Item) 获取对应的控件实例 (WBP_LobbyRow)
	UUserWidget* RowWidget = ListView_Lobby->GetEntryWidgetFromItem(Item);
	if (RowWidget)
	{
		// 在 RowWidget (WBP_LobbyRow) 内部查找名为 HighlightBorder 的控件
		UWidget* BorderWidget = RowWidget->GetWidgetFromName(TEXT("HighlightBorder"));
		if (BorderWidget)
		{
			// 切换显隐状态
			// 注意：使用 HighlightBorder 而不是 Visible，防止边框挡住鼠标点击事件导致无法选中列表项
			BorderWidget->SetVisibility(bIsHovered ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

void UMenu::RefreshTextBlock_LobbyID()
{
	// 清空底部显示文本
	TextBlock_LobbyID->SetText(FText::FromString(TEXT("")));
}

void UMenu::RefreshListView_Lobby()
{
	if (ListView_Lobby)
	{
		ListView_Lobby->ClearListItems();
	}
}




//==== 测试按钮：添加本地假房间数据，不经过Steam搜索 ====
void UMenu::OnTestAddDummyLobbyClicked()
{
	if (!ListView_Lobby)
	{
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 6, FColor::Red, TEXT("ListView_Lobby is nullptr!"));
		return;
	}

	// 模拟3个假房间
	for (int i = 0; i < 3; i++)
	{
		ULobbyListDataObject* TestObj = NewObject<ULobbyListDataObject>(this);
		TestObj->LobbyName = FString::Printf(TEXT("TestLobby_%d"), i);
		TestObj->GameMode = TEXT("Public");
		TestObj->PlayerCount = TEXT("1/4");
		TestObj->Ping = 30 + i;
		TestObj->MapName = FString::Printf(TEXT("大撒大撒大撒%d"), i);
		TestObj->SessionId = FString::Printf(TEXT("TEST_%04d"), i);
		ListView_Lobby->AddItem(TestObj);
		ListView_Lobby->AddItem(TestObj);
	}

	ListView_Lobby->RequestRefresh();

	if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 10, FColor::Green, FString::Printf(TEXT("ListView Num = %d"), ListView_Lobby->GetNumItems()));
}