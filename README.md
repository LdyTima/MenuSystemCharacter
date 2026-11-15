# MenuSystemCharacter

基于 **Unreal Engine 5.0.3 / C++** 的 **Steam 多人联机大厅**示例工程。核心成果是可复用的插件
`MultiplayerSessionsMenuSystem`：把 Steam 在线会话（OnlineSubsystemSteam）封装成 `UGameInstanceSubsystem`，
并用纯 C++ 驱动的 UMG 菜单完成「创建房间 → 搜索大厅列表 → 加入房间 → 进入 Lobby 关卡」的完整流程。

> 私有仓库 · 课程项目 `MPCourse` · 引擎关联版本 `5.0` · 平台 Windows / DX11、DX12

---

## 功能特性

**在线会话层（`UMultiplayerSessionsSubsystem`，继承 `UGameInstanceSubsystem`）**

- 封装 `CreateSession` / `FindSessions` / `JoinSession` / `DestroySession` / `StartSession`，
  通过 5 组自定义委托把异步结果广播给 UI，UI 与在线子系统完全解耦。
- Steam Presence / Lobbies 参数：`bUsesPresence`、`bAllowJoinViaPresence`、`bShouldAdvertise`、
  `bUseLobbiesIfAvailable`、`BuildUniqueId = 1`；搜索时设置 `SEARCH_PRESENCE`，
  否则 Steam 查不到房间。
- 房间自定义元数据：`LobbyName`、`MatchType`、`PlayerNum`、`MatchTime`、`DestroyScore`、
  `SelectedMap`，以 `ViaOnlineServiceAndPing` 广播，搜索端读取后填入大厅列表。
- **中文安全传输**：自定义字段写入前经 UTF-8 → Base64 编码（`ToSteamSafeString`），
  读取时解码还原（`FromSteamSafeString`），避免 Steam 会话字段对非 ASCII 字符的限制。
- 子系统名为 `NULL` 时自动退回 LAN 模式（`bIsLANMatch` / `bIsLanQuery`），
  便于无 Steam 环境下调试。
- 重复创建房间时先销毁旧会话，在 `OnDestroySessionComplete` 中用 `bCreateSessionOnDestroy`
  缓存参数并重建，避免 Steam 残留「幽灵房间」。

**菜单层（`UMenu`，继承 `UUserWidget`）**

- `BindWidget` 与蓝图 `WBP_Menu` 严格对应：大厅名称输入框、模式/地图下拉框、
  人数（2–8）、时长（10/15/20/25/30 分钟）、拆家分数（1000 起、步长 1000）加减按钮、
  创建按钮、大厅列表 `ListView_Lobby`、刷新/加入按钮、房间 ID 文本。
- 房间列表用 `ULobbyListDataObject` 承载：名称、模式、人数 `已加入/上限`、地图、Ping(ms)、
  SessionId，并保留原始 `FOnlineSessionSearchResult` 供加入使用；`WBP_LobbyRow` 悬停时
  切换 `HighlightBorder` 的显隐（用 `HitTestInvisible` 以免遮挡点击）。
- 创建成功后先 `StartSession()` 对外广播，再 `ServerTravel("/Game/ThirdPerson/Maps/Lobby?listen")`；
  加入成功后 `GetResolvedConnectString()` + `ClientTravel()` 进入主机。
- 健壮性处理：`GEngine->OnNetworkFailure()` 监听断线并强制销毁本地会话；
  会话销毁后延迟 2 秒自动重搜；`bUserClickJoin` 标记防止回调触发非预期的自动跳转。
- `Button_test` 为调试按钮，会插入本地假房间数据用于验证 ListView（正式发布前应移除）。

**项目层**

- `ALobbyGameMode::PostLogin` / `Logout` 在屏幕上输出当前人数、加入/离开玩家名。
- `Config/DefaultEngine.ini` 配置 Steam 网络驱动与默认在线子系统；
  `MenuSystemCharacter.Build.cs` 与插件 `Build.cs` 均声明 `OnlineSubsystem` /
  `OnlineSubsystemSteam` / `UMG` / `Slate` 依赖。

---

## 目录结构

```
MenuSystemCharacter/
├── Config/                             项目配置（DefaultEngine.ini 等）
├── Content/
│   ├── ThirdPerson/Blueprints/         BP_LobbyGameMode、BP_ThirdPersonCharacter
│   ├── ThirdPerson/Maps/               Lobby.umap（大厅关卡）、ThirdPersonMap.umap
│   └── __ExternalActors__/             Lobby 地图的 One-File-Per-Actor 数据
├── Plugins/MultiplayerSessionsMenuSystem/
│   ├── MultiplayerSessionsMenuSystem.uplugin
│   ├── Source/MultiplayerSessionsMenuSystem/
│   │   ├── Public/                    MultiplayerSessionsSubsystem.h、Menu.h、LobbyListDataObject.h
│   │   └── Private/                   对应 .cpp 实现
│   ├── Content/                       WBP_Menu、WBP_LobbyRow、Button_Main_Menu、字体与背景图
│   └── Resources/Icon128.png
├── Source/MenuSystemCharacter/         主模块、LobbyGameMode、*.Target.cs、*.Build.cs
├── MenuSystemCharacter.uproject
├── MenuSystemCharacter.sln
├── 启动.txt                            本机启动命令示例（路径需按实际安装位置修改）
├── .gitignore  /  .gitattributes
└── README.md
```

---

## 环境要求

| 项目 | 版本 / 说明 |
| --- | --- |
| 引擎 | Unreal Engine **5.0**（在 5.0.3 上开发），`.uproject` 中 `EngineAssociation: "5.0"` |
| 编译器 | Visual Studio 2022 / MSVC + 「使用 C++ 的桌面开发」工作负载、Windows SDK |
| 平台 | Windows 64 位；项目默认图形 RHI 为 DX12，`启动.txt` 使用 `-dx11` 启动 |
| Steam | 已安装并**登录** Steam 客户端；引擎自带 `OnlineSubsystemSteam` 插件（Steamworks SDK） |
| 测试 | 建议两个不同 Steam 账号 / 两台机器，或打包后多开；同一账号使用 AppID 480 时无法互相加入 |

---

## 编译与运行

1. 克隆仓库（私有仓库需有访问权限）：

   ```bash
   git clone https://github.com/LdyTima/MenuSystemCharacter.git
   ```

2. **补齐引擎模板素材**（见下方「版本控制说明」）：`Content/StarterContent`、
   `Content/Characters`（Mannequins）等 UE 第三人称模板自带资源未纳入版本控制。
   最省事的做法是先用 UE5 的「Third Person / C++」模板新建一个同名项目，
   再把本仓库的 `Source/`、`Config/`、`Plugins/`、`Content/ThirdPerson/`、
   `Content/__ExternalActors__/` 覆盖过去；或直接从原始工程拷贝上述目录。

3. 右键 `MenuSystemCharacter.uproject` → **Generate Visual Studio project files**，
   然后打开 `.sln` 以 `Development Editor / Win64` 编译；也可直接用 UnrealBuildTool：

   ```bash
   "D:/Program Files/Epic Games/UE_5.0/Engine/Build/BatchFiles/Build.bat" ^
     MenuSystemCharacterEditor Win64 Development -Project=".../MenuSystemCharacter.uproject" -WaitMutex
   ```

4. 启动编辑器（确保 Steam 客户端已登录）。`启动.txt` 里是作者本机的一条 PowerShell
   启动命令示例，其中引擎与工程路径为绝对路径，请按自己机器修改。

5. 运行菜单关卡，点击「创建大厅」填写房间参数并创建；另一端点「刷新」搜索列表，
   选中房间后点「加入」。主机创建成功后会 `ServerTravel` 到 `Lobby?listen`，
   客户端通过解析出的连接地址 `ClientTravel` 进入同一张 Lobby 地图。

> 打包测试时，若未通过 Steam 启动，需要在可执行文件旁放置内容为 `480` 的
> `steam_appid.txt`；正式发布请换成自己的 Steam AppID。

---

## Steam / 会话关键配置

`Config/DefaultEngine.ini`：

```ini
[/Script/Engine.GameEngine]
+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/OnlineSubsystemSteam.SteamNetDriver",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")

[OnlineSubsystem]
DefaultPlatformService=Steam

[OnlineSubsystemSteam]
bEnabled=true
SteamDevAppId=480        ; Spacewar 测试用 AppID，正式发布替换为自己的 AppID

[/Script/OnlineSubsystemSteam.SteamNetDriver]
NetConnectionClassName="OnlineSubsystemSteam.SteamNetConnection"
```

插件 `MultiplayerSessionsMenuSystem.uplugin` 中已声明启用
`OnlineSubsystem` 与 `OnlineSubsystemSteam`。若要用 LAN 调试，
把 `DefaultPlatformService` 改为 `Null`，代码会自动切换为 LAN 查询/创建。

---

## 版本控制说明

按 UE 项目惯例，本仓库**只纳入源码、配置、插件描述和自定义内容资源**，以下目录由 `.gitignore` 排除：

- 编译与缓存产物：`Binaries/`、`Intermediate/`、`Saved/`、`DerivedDataCache/`、
  `Build/`（打包输出）、`.vs/`、`Plugins/*/Binaries/`、`Plugins/*/Intermediate/` 及 `*.pdb/.obj/.dll/.exe` 等。
- 引擎自带模板素材（体积约 1 GB，可从 UE 第三人称模板重新获取）：
  `Content/StarterContent/`、`Content/Characters/`。
- 本地开发机相关信息：`Config/DefaultEngine.ini` 中 `AndroidFileServer` 的
  `SecurityToken` 已在提交前移除（该令牌由编辑器在本机生成，删除后会自动重建，
  不影响联机功能）；`启动.txt` 仅作为示例保留，路径需自行修改。
- `.gitattributes` 把 `.uasset` / `.umap` / 图片 / 字体等标记为二进制，
  避免 Windows 换行转换破坏资源文件。

---

## 已知限制与素材说明

- 部分源码（如 `LobbyGameMode.cpp`）的中文注释是 **GBK 编码**，在部分编辑器/网页中会显示乱码，
  建议后续统一为 UTF-8；本次提交保留原始字节，未做转码。
- `SteamDevAppId=480` 是 Valve 公开的 Spacewar 测试 ID，仅用于学习调试，
  不能用于发布，也不支持同一 Steam 账号多开互加。
- `Button_test` 假房间数据是调试代码（当前实现会向列表重复添加条目），发布版本应移除。
- 插件 `Content/Assets` 内的中文字体与背景图片来自第三方素材，文件名已标注「商用需授权」，
  版权归原作者所有，仅用于本课程学习演示；公开或商用前请自行取得授权并替换。
- 项目基于 UE 5.0，升级到 5.1+ 时需核对 `OnlineSubsystemSteam` / `IOnlineSession`
  相关 API 变动（UE5.1 起会话接口逐步有调整）。

---

## 项目背景

`MPCourse` 课程作业 / 学习项目，目标是掌握 UE5 C++ 在线子系统、GameInstanceSubsystem、
异步委托、UMG `BindWidget` 与 `ServerTravel`/`ClientTravel` 联机流程。
插件作者：`ldy`（见 `.uplugin` 的 `CreatedBy` 字段）。
