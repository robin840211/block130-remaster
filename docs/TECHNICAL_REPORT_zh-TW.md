**BLOCK 1.30 remaster：拆解、相容修補與功能擴充技術報告**

[English](TECHNICAL_REPORT.md) | [繁體中文](TECHNICAL_REPORT_zh-TW.md)

目前成品採用「保留原遊戲機器碼、恢復其資料與呼叫介面、以新 C 程式接入擴充功能」的架構。原本的物理、碰撞、道具、繪圖與流程仍有大量程式直接在原 EXE 中執行；新增的編輯器、選單、音效控制與相容處理則由可編譯的 C 原始碼提供。這讓遊戲在恢復可玩後，能逐步增加功能，同時沿用原有手感與素材。

主畫面現在顯示 `Version 1.30 remaster`。本報告依目前的程式碼、反編譯資料、建置清單及各階段測試紀錄整理；歷史測試對應的版本在證據表中分開標示。

**一、目前真正執行的是什麼**

```mermaid
flowchart TD
    EXE[block130.exe：原遊戲程式與內嵌素材]
    SHIM[B130D.dll：自製相容與功能擴充]
    RENDER[B130R.dll：cnc-ddraw 顯示相容層]
    SCREEN[OpenGL 視窗輸出：960×720]
    OLD[原 EXE 函式：物理、字型、音效、動畫、狀態機]
    FILES[wave 音效包、custom 關卡、設定與紀錄]
    EXE -->|匯入 DirectDrawCreate| SHIM
    SHIM -->|轉交 DirectDrawCreate| RENDER
    RENDER --> SCREEN
    SHIM -->|改接指定 CALL 或函式入口| EXE
    SHIM -->|直接呼叫已確認介面| OLD
    SHIM <--> FILES
```

| 檔案／模組 | 實際責任 |
| --- | --- |
| `block130.exe` | 原始遊戲主體，保留機器碼、圖集、原有 50 關資料與 Windows 程式入口；磁碟內容有三處固定修補。 |
| `B130D.dll` | 本專案自行撰寫的擴充層，包含圖集上傳修正、音效包與音量控制、選單、關卡編輯器、試玩及輸入流程。 |
| `B130R.dll` | 固定版本 cnc-ddraw v7.1.0.0，承接舊 DirectDraw 介面與畫面呈現。 |
| `ddraw.ini` | 視窗大小、縮放、顯示後端與更新節奏。在 OPTIONS 儲存的顯示設定會於啟動時寫入。 |
| `block130-modern.ini` | 音效包、BGM／SE 開關、顯示設定與滑鼠移動訊息限制。 |
| `block130.dat`、`block130.sys` | 原遊戲使用的紀錄與設定。 |
| `block130-run.sav` | 執行檔旁的單筆 TIME TRIAL 進度。 |
| `wave/original`、`wave/arcade`、`wave/custom` | 執行檔旁的三個音效目錄，CUSTOM 存放玩家自備的 WAV。 |
| `custom` | 可交換的自訂關卡 TXT。 |
| `LICENSES/` | 原版 BLOCK 1.30 著作權聲明（2000-11-02）、Remaster 與渲染器授權聲明。 |

DLL 在這裡是已編譯的機器碼模組。它與 EXE 載入同一個行程，所以能讀取原遊戲的記憶體、呼叫原函式，原遊戲也能跳進 DLL 的新函式。新程式的主要承載者是 `B130D.dll`；現代顯示相容性的主要承載者是 `B130R.dll`。兩者的角色不同。

實作入口可見 [compat.c](../src/compat.c)、[editor.c](../src/editor.c) 與 [options.c](../src/options.c)。

**二、從 EXE 建立可操作的程式地圖**

首先固定分析樣本。原 EXE 為 32 位元 x86 PE，大小 311,296 bytes，image base 是 `0x400000`。原檔 SHA-256 為：

```text
1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea
```

固定樣本的用途，是讓每個指令位址、資料位置與修補點都有明確對象。建置工具會先核對原 EXE 雜湊及欲修改的原始位元組。這套固定地址的擴充依賴此版本的記憶體配置。

接著分成三條互相核對的路徑：

1. **PE 與資源分析**：找出匯入的 Windows／DirectX 函式、程式區段、字串與內嵌資源，確認視窗初始化及圖像、關卡資料所在位置。
2. **反組譯與反編譯**：使用 Ghidra 11.4.2 headless 產生函式清單、交叉參照與 C 形式輸出，從字串、API 呼叫及資料存取追查函式用途。
3. **執行驗證**：在隔離桌面的行程中讀取遊戲狀態與畫面，讓實際結果核對靜態推論。

Ghidra 產生的 `FUN_0040xxxx`、`DAT_004xxxxx` 是依位址建立的名稱。我們透過行為判讀再建立用途名稱與結構定義。例如某函式讀取滑板座標、球位置與速度，接著更新碰撞與磚塊型別，便能追出物理更新；某資料陣列固定每次跳 `0x490` bytes，且共處理 390 筆，就能追出方塊結構。

| 位址（VA） | 已確認角色 |
| --- | --- |
| `0x4012d0` | 原關卡初始化，包括方塊、碎片及遊戲初始狀態。 |
| `0x402290` | DirectDraw 初始化。 |
| `0x402420` | 原圖集載入。 |
| `0x4026c0`、`0x4028e0` | 字型繪製、文字寬度。 |
| `0x4029f0` | 滑板、球與碰撞物理。 |
| `0x406c00` | 遊戲畫面繪製。 |
| `0x407fa0` | 每幀更新與狀態分派。 |
| `0x409030` | 原視窗訊息處理。 |
| `0x421308` | 遊戲狀態值。 |
| `0x4290d8` | 390 筆方塊資料起點。 |

地址須區分「檔案偏移」與「載入後的虛擬位址 VA」；修補匯入字串使用前者，執行期呼叫原函式使用後者。PE 區段配置負責兩者的對應。[Microsoft PE 格式說明](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)

目前恢復成果為 342 個辨識函式中 341 個輸出 C，其中 44 個遊戲相關函式另外整理；77 個函式含反編譯警告，唯一未成功輸出的函式位於 CRT 數學區。這些數字代表工具輸出的涵蓋情形，完整重建還需要解決全域型別、x87 浮點堆疊與 API 介面。詳見 [SOURCE_MAP_zh-TW.md](../analysis/SOURCE_MAP_zh-TW.md) 及 `source-map.json`。

**三、圖像、透明色與關卡如何拆出來**

原 EXE 的資源區提供了兩個很重要的資料來源：

| 資源名稱 | 內容 | 解讀方式 |
| --- | --- | --- |
| `BITMAP` | 640×272、8-bit DIB | 同一張圖集容納磚塊、字型、滑板、圖示等素材；每個像素儲存調色盤索引。 |
| `DATA` | 161×136、4-bit DIB | 以不同顏色代表關卡物件，橫向 10 關、縱向 5 關。 |

原關卡其實能當成「用顏色寫成的資料表」讀取。每關占圖集中 16×27 的區塊，實際使用其中 15×26 格。第 `s` 關、第 `x` 欄、第 `y` 列對應：

```text
atlas_x = (s % 10) * 16 + 1 + x
atlas_y = floor(s / 10) * 27 + 1 + y
```

依原載入函式中的顏色分支，將色值映射為物件型別後，就能輸出 `stages.json`，並寫出可編譯的 `stage_loader.c`。50 關總共 19,500 格；驗證包含格子型別、相鄰碰撞旗標與過關目標計數。未修改的 JSON 回填 EXE 可與原 EXE 逐位元組一致；既有單格修改測試只改變 DATA 範圍內一個 byte。

這裡有兩種關卡入口：原有 50 關仍由 EXE 中的 DATA 載入；編輯器自訂關卡從 TXT 載入，再轉成相同的原生方塊記憶體結構。因此編輯器能表達原 DATA 初始色碼沒有提供、但遊戲碰撞過程會產生的碎裂型別。

資源提取／回填工具是 [recover_assets.py](../tools/recover_assets.py)，可編譯的恢復模組是 [stage_loader.c](../analysis/src/stage_loader.c)。

**四、讓原程式在現代視窗中正常呈現**

原程式會要求獨占模式及 `640×480×8-bit` 顯示模式，畫面靠 DirectDraw surface、色鍵、BltFast 與 Flip 呈現。「黑畫面時 ESC 仍能退出」這一現象，把調查重點引向畫面呈現與初始化路徑。原版在現代系統上的黑畫面及低於 3 FPS 是實際觀察到的現象；為避免打亂使用中的桌面，未在使用中的桌面重跑原版獨占模式，因此歷史低 FPS 的單一根因仍未被實驗隔離。

磁碟 EXE 的三處修改如下：

| 檔案偏移 | 修改 | 用途 |
| --- | --- | --- |
| `0x1a05c` | `DDRAW.dll` 改為同長度的 `B130D.dll` | 讓 Windows 載入我們提供的 DirectDrawCreate 入口。 |
| `0x8eca` | 調整建立視窗時的 style | 先建立隱藏的一般視窗，由相容層設定尺寸並呈現。 |
| `0x906c` | 啟動恢復判斷改查 sprite surface | surface 已建立後才執行恢復。 |

第三項來自實際故障定位：改成視窗後，初始化期間的 `WM_ACTIVATEAPP` 可能提早進入 surface 恢復；原處理只檢查 DirectDraw 物件，但 sprite surface 尚未配置，曾在 `0x4025a6` 觸發空指標存取。改檢查更晚建立的 sprite surface，補上了這個初始化順序缺口。

`B130R.dll` 以 cnc-ddraw 相容介面承接原遊戲的 DirectDraw 操作。交付設定採 OpenGL 呈現（無法使用時退回 GDI）、960×720 視窗、平滑縮放（`shader=` 留空時 cnc-ddraw 使用內建的 Catmull-Rom 濾鏡）及約 60 Hz 的 Flip 模擬。遊戲內部仍以 640×480 計算座標；視窗變大由顯示層處理，碰撞座標因此能沿用。

此外，原圖集上傳路徑換成直接讀取 DIB 像素、Lock surface、依 pitch 寫入索引像素、Unlock，再設定色鍵。這確保原始圖集中具有語意的索引值能進入相容 surface。

早期功能驗證記錄顯示，8 秒遊玩中遊戲迴圈約為 59.055～61 FPS，球持續活動、過關磚塊數由初始 55 降至 46。這是相容版本的遊戲迴圈測量，並與畫面內容核對；原遊戲自身 FPS 顯示使用另一種歷史估算，數字可能不同。

**五、紫色透明與文字陰影為何要分開處理**

圖集中透明的規則是「調色盤索引 71／`0x47`」，該索引 RGB 為紫色 `(255,0,255)`。原程式以 `SetColorKey` 設上下界均為 71，再以來源色鍵旗標繪圖。這個索引是透明標記；遊戲中其他索引的紫色仍可以是可見圖案。

圖集上傳時固定保留索引 71，再讓原有色鍵合成，解決透明標記出現在畫面的問題。圖集裡共有 113,204 個透明標記像素；抽查的合成畫面中，透明索引像素數為 0。

文字陰影則涉及另一件事：8-bit 調色盤的保留項目。圖集來源 index 255 是深色 `(4,4,4)`，但實際顯示調色盤把 255 保留為白色；直接照搬索引會把字體暗邊畫成白色。同時白色關卡背景正好需要 framebuffer 的 index 255。

最後採用的處理是在上傳圖集時讀回「實際生效的調色盤」，將來源中被保留色改變的項目映射到最接近的可見色，並固定保留透明索引 71。當時驗證的映射是來源 255→目標 0、來源 0→目標 3；其餘索引保留。圖集的字體暗邊因此恢復，framebuffer 的白背景也保留。

陰影修正階段逐點核對 174,080 個圖集像素，與預期的調色盤轉換結果零差異，再對照主畫面的參考截圖確認字型外框。[圖集上傳實作](../src/compat.c)

**六、新功能究竟如何植入原遊戲**

Windows 原本會依 EXE 的匯入資訊尋找 `DirectDrawCreate`。把匯入模組名稱改為 `B130D.dll` 後，我們的 DLL 匯出同名、同呼叫規約的入口。遊戲第一次呼叫它時，擴充層完成初始化與掛鉤，然後把真正的 DirectDraw 建立工作轉交給 `B130R.dll`。

`DllMain` 只保存自身 module handle 並停用不需要的 thread 通知；主要安裝工作放在 `DirectDrawCreate`。`B130R.dll` 透過自身目錄的完整路徑搭配 `LoadLibraryExW` 載入，再以 `GetProcAddress` 取得函式位址。這與 Windows 的模組載入介面相符。[LoadLibraryExW 文件](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw)

掛鉤分為以下幾種：

| 手法 | 本專案用途 | 執行結果 |
| --- | --- | --- |
| 改寫某個 `CALL` 的目標 | 每幀入口、主畫面、版本字串、音效載入、試玩結果文字 | 僅指定呼叫點轉入新函式。 |
| 在函式入口寫入 `JMP` | 圖集上傳、OPTIONS、音量與暫停介面 | 原本進入該函式的執行流程轉入替代實作。 |
| trampoline | FREE MODE 暫停視窗仍需呼叫原繪製流程 | 保存被改寫的完整入口指令，執行後跳回原函式後續位置。 |
| 串接 WndProc | 依場景處理 ESC、右鍵與編輯器輸入 | 以 `SetWindowLongPtrA` 接入新訊息處理函式，其他訊息交回原程序。 |

x86 的相對 CALL／JMP 在這些修補點使用 5 bytes，位移計算是：

```text
relative_distance = target_address - (patch_address + 5)
```

安裝時先核對原指令或原 CALL 目標，再以 `VirtualProtect` 暫時允許寫入，完成後恢復保護並 `FlushInstructionCache`。磁碟 EXE 的三處修補負責讓擴充層進場；後續較多的分支修補是在當次行程記憶體中完成。

呼叫原函式必須遵守它的 ABI，也就是參數傳遞、堆疊清理、回傳值與資料排列。音效 Load／Play／SetVolume 經反組譯確認使用 stdcall；文字及選單 helper 使用 cdecl。這種細節須看機器碼與 `ret` 行為確認，否則可能表面上呼叫成功，之後卻因堆疊位置錯誤而崩潰。

原生方塊結構大小 `0x490`、球結構大小 `0x28`，都以 C 結構及編譯期尺寸／偏移檢查固定下來。DLL 寫入這些結構後，原程式便能照原方式使用。[original_layout.h](../src/original_layout.h)

**七、各項擴充如何接上原系統**

音效包先從歷史發行包取得素材。公雞叫版本出自 Loxa 2000 年發行包的封存副本。原封存包、WAV 雜湊及原始檔名對應保存在 [音效來源 manifest](../assets/arcade-wave-sources.json)。目前提供 ORIGINAL／ARCADE／CUSTOM。

實作上把原先 20 個載入音效的 CALL 接到路徑轉換函式，改從 `wave/original`、`wave/arcade` 或 `wave/custom` 讀取，仍使用原音效引擎建立與播放音效。切換時釋放舊 slot、載入新包並將各 slot 音量設回既定預設值，再套用目前的 BGM／SE 開關。BGM／SE 開關依用途分類 slot，對 DirectSound secondary buffer 套用靜音衰減，保留主音量與播放位置；設定寫入 `block130-modern.ini`。缺少或無效音效沿用空 slot 的簡單處理。

主選單保留原 logo 與版權畫面，由繪製 wrapper 依序顯示 GAME START、RANKING、LEVEL EDITOR、OPTIONS 與 EXIT GAME。OPTIONS、ADJUST VOLUME 與暫停介面的內容由新 C 程式控制，字型、圖示與滑桿素材則直接呼叫原遊戲繪製函式。

TIME TRIAL 在進入關卡、選擇 END GAME 或遊玩中關窗時，將單筆進度寫入 `block130-run.sav`。過關後若還有下一關，就記錄下一關。下次選擇 TIME TRIAL 時，程式在輸入姓名前顯示 RESUME?。CONTINUE 會還原姓名與名次，從該關開頭重新初始化，再恢復當關與累計時間。RESTART 使存檔失效並進入姓名輸入，CANCEL 返回模式選單。進入結局時存檔也會失效。

新增彈窗沿用原動畫函式。原動畫依賴全域的 56-byte dialog record，於是擴充層為每個新視窗保存自己的 record；每次同步呼叫時，先保存原 slot、放入這個新視窗的狀態、呼叫原繪製／展開／收合函式、取回更新結果，最後還原原 slot。這樣既沿用原速度與邊框，又能讓多種新視窗各自保存狀態。

編輯器採 15×26 格、每格 32×16，直接顯示原圖集素材。關卡文字格式是 `BLOCK130 LEVEL 1`，後面為 26 列、每列 15 個整數；`-1` 表示空格，`0..17` 表示原生物件型別。讀取先完成解析與驗證，再替換草稿；儲存先完整寫入暫存檔，再替換目標檔。可用的錯誤提示包含格式、型別、名稱及缺乏可破壞目標等情況。

試玩接的是原遊戲執行流程：

1. 保存排行榜、時間、解鎖、關卡與模式等持久狀態。
2. 呼叫原關卡初始化函式，建立球、滑板與相關運行狀態。
3. 以草稿重建 390 筆方塊，設定型別、相鄰碰撞旗標、碎片初值與過關計數。
4. 進入原 READY／GO 狀態，之後由原物理與碰撞程式運行。
5. 過關或失敗沿用原動畫、音效與點按流程，再返回編輯器並還原持久狀態。

TRY AGAIN 立即重建 READY，並把收合中的暫停視窗交回原生 pause slot 繼續繪製；BACK TO EDITOR 立即切回編輯器。ESC／右鍵由串接的 WndProc 依目前場景處理，再把其餘訊息交回原視窗程序。

碎裂磚塊的核心是原引擎已經存在的型別：`0↔1`、`2→3→4→2`、`7↔8`、`10↔11`、`16↔17`。右側選取同一格時循環型別，存檔與試玩沿用該值。耐久度與碰撞後的變化仍由原碰撞函式決定，並會受到球大小與部分磚塊的擊中方向規則影響。

**八、在隔離桌面驗證**

驗證工具透過 `CreateDesktop` 建立未切到前景的 Win32 desktop，再在其中啟動測試副本。測試以視窗訊息提供按鍵與滑鼠事件，並把測試行程中的 GetCursorPos／SetCursorPos 接到私有座標。原遊戲 READY、滑板與暫停流程中的游標定位因此留在測試行程內。

畫面從遊戲的 indexed surface 讀出，再用實際調色盤轉成 PNG；狀態與幀數直接從已確認的記憶體位置讀取。音效測試使用保留格式與長度的靜音 PCM 素材，核對載入路徑、buffer 狀態與實際 GetVolume 回傳值。聲音內容是否正確仍需實際聆聽確認。

| 探測 | 範圍 |
| --- | --- |
| [verify_isolated.py](../tests/verify_isolated.py) | 啟動、主畫面與遊玩：8 秒遊玩、約 59～61 FPS、球與磚塊實際更新、圖集與調色盤擷取、ESC 離開。 |
| [verify_sound_packs.py](../tests/verify_sound_packs.py) | 各音效包的載入路徑、重複切換、按住點擊、重啟後保存、空音效包。 |
| [verify_dialog_audio.py](../tests/verify_dialog_audio.py) | 原生展開／收合動畫、BGM／SE buffer 音量、一般及 FREE MODE 控制。 |
| [verify_editor.py](../tests/verify_editor.py) | 每種可選物件、儲存／載入、無效檔案、原生試玩記錄、暫停選單、結果返回與持久狀態還原。 |
| [verify_navigation.py](../tests/verify_navigation.py) | 主畫面、原有選單、排行榜與輸入名稱的 ESC 及右鍵返回路徑。 |
| [verify_actions.py](../tests/verify_actions.py) | 重試／返回即時行為、change 音效呼叫、持久狀態還原、立即離開。 |
| [verify_damage.py](../tests/verify_damage.py) | 五組碎裂切換、按住只切一次、選取記憶、TXT 儲存載入、原生試玩記錄及主畫面文字。 |
| [verify_recovery.py](../tests/verify_recovery.py)、[verify_stage_loader.c](../tests/verify_stage_loader.c) | 50 關、19,500 格的獨立 C 載入模組比對。 |

上述探測分別涵蓋靜態分析、資料比對與隔離行程執行。完整 50 關通關、所有電腦／DPI／GPU 後端及全部可聽音效組合仍需各自的驗證。每項探測在 `obj/verify/` 寫出 JSON 報告，記錄執行檔、DLL、設定與探測程式的雜湊，使結果可追溯到對應的產物。

**九、原始碼恢復到哪個程度**

| 層次 | 現況 | 後續可做的事 |
| --- | --- | --- |
| 資產與關卡資料 | 圖集、透明索引、50 關 JSON 及資源回填工具已恢復。 | 編輯素材與既有關卡。 |
| 原程式語意 | 大部分函式有反編譯 C、地址與交叉參照。 | 繼續追查規則與呼叫點。 |
| 獨立恢復模組 | `stage_loader.c` 可編譯並與原資料比對。 | 作為完整重建的資料載入基礎。 |
| 新增程式 | 相容層、編輯器、選單及音效控制有可建置 C 原始碼。 | 持續擴充、重建 B130D.dll。 |
| 整個遊戲由 source 重建 | 尚需完成原物理、全域資料、平台介面與完整狀態機整理。 | 形成可獨立編譯的完整遊戲專案。 |

反編譯能把機器碼整理成接近 C 的表示；原作者的變數名稱、註解與專案結構通常已在編譯時消失，需要重新命名與設計。尤其原程式使用 x87 浮點計算，輸出中的 `extraout_ST*`、`unaff_*` 需要對照指令和執行結果消解。

若下一階段以玩法擴充為主，現有架構已適合新增關卡內容、介面、流程與部分道具行為。若要大改物理、座標系、多人模式或跨平台，完整恢復核心狀態與平台分層會更有長期價值。可逐一把模組改為可編譯 C，先接回原遊戲比對行為，等全部核心模組成熟後再建立新的 EXE 入口。

**十、單一執行檔可採用的三條路**

可行性要依期望的「單一」來定義。原遊戲的圖集與原始關卡已在 EXE，音效、設定與紀錄則有外部檔案；現在又多了可編輯的 `custom`。因此程式碼整合、下載包裝與可變資料儲存是三個可分別決定的問題。

| 方式 | 對使用者的形式 | 工程內容 | 對目前遊戲的影響 |
| --- | --- | --- | --- |
| 單一發行 EXE，啟動時展開 | 下載／轉交一個檔案，執行時產生工作檔案。 | 內嵌目前 EXE、DLL、設定及資產，展開到版本化位置後啟動。 | 最接近現有可玩版本，可保留目前程式架構。 |
| 將擴充碼與渲染整合入 PE | 程式本體可只剩一個 EXE，仍可讀外部音效及關卡。 | 新 section、入口啟動碼、匯入／重定位與初始化處理；或把可取得的元件 source 重編譯整合。 | 保留原遊戲機器碼，但包裝與載入部分工程量較大。 |
| 完整 source 重建 | 原核心、新功能與選定後端由同一專案連結成 EXE。 | 完成物理與狀態恢復、平台介面、資源與音效載入，以及行為比對。 | 最利於長期擴充，也最容易在細節上改變原手感。 |

第一條路是目前最直接的發行簡化。實作時要讓音效包、自訂關卡與存檔具有穩定位置，並處理更新及同時啟動。目前新增的音效包、custom 與 modern.ini 以 EXE 所在目錄為資料根；原遊戲的 block130.dat／block130.sys 則用相對檔名開啟，以行程目前工作目錄（CWD）為準。因此啟動器需要分別安排 EXE／資產位置與 CWD，或改接原存檔路徑，再決定穩定的使用者資料位置。這也是從其他工作目錄啟動、或解包至暫存位置時需要處理的差異。

第二條路要處理 Windows loader 原本替各模組做的工作。PE 具有 section、匯入表、重定位及可能存在的 TLS 初始化資訊；把 DLL byte 放進 EXE 資源後，還需要載入或重連結策略。現行 EXE 靜態匯入 B130D.dll，Windows 會在進入程式入口前解析該依賴，若採內嵌啟動碼，也要同步重整這個啟動依賴。[Microsoft PE 格式說明](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format)

本專案自製 DLL 有 source，適合轉成可連結的模組。cnc-ddraw 也提供 source，但要評估其 DLL 入口、全域狀態、資源及設定如何適應整合，才可確認靜態合併方案。MIT 授權文字應隨採用的元件一併保留。[cnc-ddraw v7.1.0.0 LICENSE](https://github.com/FunkyFr3sh/cnc-ddraw/blob/v7.1.0.0/LICENSE)

第三條路能直接建立完整遊戲專案，DLL 是否分開就變成連結與部署選擇。即使做到程式本體單一 EXE，Windows 系統 API 仍由作業系統提供；自訂關卡與存檔保留成外部資料，則有利於編輯與交換。

以目前成果判斷：若目的是更方便傳給別人，單一發行包最合適；若目的是持續擴充玩法，目前 DLL 架構已能承接相當多變更；若目的是取得完整可維護的遊戲 source，應優先逐步恢復核心模組。物理與狀態原始碼的恢復，可獨立於發行檔案數量持續進行。

**十一、現有資料與建置入口**

| 位置 | 內容 |
| --- | --- |
| `original/` | 本機保存的原始 EXE、資產與發行封存，Git 忽略。 |
| `bin/` | 目前可玩 EXE、DLL、設定、自訂關卡與音效包，Git 忽略。 |
| `release/` | 單檔 Patcher 的輸出目錄，Git 忽略。 |
| `obj/` | MSBuild 將擴充 DLL 寫入 `native/`，相依套件解壓至 `deps/`。PowerShell 建置另在 `obj/` 產生 DLL 與 `build-manifest.json`。Git 忽略此目錄。 |
| `assets/wave/original/`、`assets/wave/arcade/` | 本機音效包，分別為 18 與 20 個 WAV，Git 忽略。 |
| `analysis/generated/` | 本機產生的資源、圖集、關卡與反編譯輸出，Git 忽略。 |
| `toolchain.local/` | 恢復工具使用的本機 Ghidra、JDK 與 Python 函式庫。 |
| [src/compat.c](../src/compat.c) | DirectDraw 轉交、圖集修正、音效與原生選單接入。 |
| [src/editor.c](../src/editor.c) | 編輯器、試玩、主選單、彈窗、版本文字與輸入流程。 |
| [src/options.c](../src/options.c) | OPTIONS 面板、設定儲存，以及啟動時寫入 `ddraw.ini`。 |
| [src/level_file.c](../src/level_file.c) | TXT 解析、驗證與輸出。 |
| [tools/build_compat.ps1](../tools/build_compat.ps1) | MSVC x86 編譯，`/O2 /MT /LD /W4 /WX`，產生 `obj/B130D.dll` 與來源 manifest。 |
| [patcher/install.cpp](../patcher/install.cpp) | 核對原 EXE、三處固定修補、渲染器與音效資產包裝。 |
| [tools/Invoke-Recovery.ps1](../tools/Invoke-Recovery.ps1) | 擷取資源並以 Ghidra 反編譯，輸出到 `analysis/generated/`。 |
| [analysis/SOURCE_MAP_zh-TW.md](../analysis/SOURCE_MAP_zh-TW.md) | 資源格式、函式位址、記憶體與恢復操作。 |

在專案根目錄內，重建擴充 DLL 並更新遊戲資料夾：

```powershell
msbuild .\block130-remaster.sln /m
Start-Process .\release\Block130Patcher.exe -ArgumentList '--source original --output bin' -Wait -NoNewWindow
```

首次建置會下載並核對 cnc-ddraw 7.1.0.0 和 miniz 3.1.2。快取與編譯中繼檔位於 `obj/`。Patcher 內嵌兩個 DLL、設定與授權，可離線使用。命令列可加上 `--original assets/wave/original --arcade assets/wave/arcade` 或指定 ZIP。授權檔集中在輸出目錄的 `LICENSES/`。使用 Python 可執行 `python tests/verify_patcher.py`，測試需要 `original/block130.exe`。

目前可持續擴充的基礎，來自四項已建立的契約：固定版本與地址、原生資料結構、正確的函式呼叫規約，以及可重現的畫面／狀態驗證。DLL 讓這些新程式能進入原遊戲；逆向分析建立的契約，則讓新舊程式能以相同規則共同運作。
