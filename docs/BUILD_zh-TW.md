# 相容層原始碼

[English](BUILD.md) | [繁體中文](BUILD_zh-TW.md)

`compat.c`、`editor.c`、`options.c` 與 `level_file.c` 編譯成 32 位元 `B130D.dll`。它將 DirectDraw 建立轉交給固定版本的 cnc-ddraw `B130R.dll`，並以索引 surface 複製取代 Block 1.30 的圖集上傳函式。上傳器讀回實際生效的調色盤，將受保留調色盤項目影響的來源色，轉為最接近的不透明色。來源圖集的深色索引 255 因此映射至黑色索引 0，framebuffer 的索引 255 則維持白色。來源色鍵 71 與未受影響的索引保持原值。

渲染器在記憶體保存並合成原本 640×480 的索引 surface，再透過 OpenGL（部分 1600×900 螢幕上 GDI 縮放會抖動；OpenGL 無法使用時渲染器會退回 GDI） 以設定的視窗大小呈現。`ddraw.ini` 設定 `game_handles_close=true`，讓視窗關閉鈕與 Alt+F4 進入遊戲自己的關閉流程並儲存紀錄與設定；若未設定，渲染器會直接結束行程而不儲存。另外使用 960×720、nearest-neighbor 縮放、60 Hz Flip 模擬與視窗模式。遊戲沿用原有規則、圖像、音效引擎與存檔格式。

OPTIONS 的 SOUND 頁有 SOUND PACK 列，提供 ORIGINAL、ARCADE 與 CUSTOM。點選後立即重新載入音效包並播放開場音效。按 SAVE 後選擇存於 EXE 同目錄的 `block130-modern.ini`，區段為 `Audio`、鍵名為 `SoundPack`，初始值為 `original`。音效由 EXE 相對路徑 `wave/original`、`wave/arcade` 或 `wave/custom` 載入。缺少音效時沿用原載入器的靜默空 slot 處理。

## 建置

使用 Visual Studio 2022 的「使用 C++ 的桌面開發」開啟 `block130-remaster.sln`，建置 Release / Win32。也可在 Developer PowerShell 執行下列指令。第一行產生單檔工具，第二行用本機原版建立遊戲目錄。

```powershell
msbuild .\block130-remaster.sln /m
Start-Process .\release\Block130Patcher.exe -ArgumentList '--source original --output bin' -Wait -NoNewWindow
```

首次建置會下載並核對 cnc-ddraw 7.1.0.0 和 miniz 3.1.2。快取與編譯中繼檔位於 `obj/`。Patcher 內嵌兩個 DLL、設定與授權，可離線使用。命令列可加上 `--original assets/wave/original --arcade assets/wave/arcade` 或指定 ZIP。授權檔集中在輸出目錄的 `LICENSES/`。使用 Python 可執行 `python tests/verify_patcher.py`，測試需要 `original/block130.exe`。

| 檔案偏移 | 修改 |
| --- | --- |
| `0x1a05c` | 透過 `B130D.dll` 匯入 DirectDraw 建立函式 |
| `0x8eca` | 建立隱藏的一般視窗，由渲染器調整尺寸並顯示 |
| `0x906c` | sprite surface 建立後才處理啟用恢復 |

執行時，shim 以原 cdecl 介面將 VA `0x402420` 的載入器轉接至 `upload_bitmap`。原二進位檔固定 image base 為 `0x400000`。複製前檢查資源尺寸與格式、載入器位元組、Lock 結果及目的 pitch。

`0x40a5c0` 的 OPTIONS 函式以 `options.c` 的 C 實作取代，沿用原對話框動畫、點陣字型與渲染器調整後的游標。畫面是分類面板（DISPLAY、SOUND、OTHER，以及 SAVE、DEFAULTS、CLOSE）加上設定面板；RESET YOUR DATA 仍開啟原生子視窗；它在 `0x408458` 的 CALL 另包一層，YES 重設後會關閉該視窗（原版不會），並清除 `block130-run.sav`。輸入名稱頁面的 `WM_CHAR` 會先排入佇列，在原版頁面繪製前套用：可列印 ASCII、最多 7 字、Backspace，以及代表頁面最後一項的 Enter。設定先留在工作副本，按 SAVE 才寫入 `block130-modern.ini` 的 `[Display]`、`[Input]` 與 `[Audio]`。全螢幕（cnc-ddraw 的切換訊息）與視窗大小（320×240 的倍數，限制在螢幕工作區內）立即生效（大小變更以一次視窗拖曳 `WM_ENTERSIZEMOVE`／`WM_SIZING`／`WM_EXITSIZEMOVE` 的形式送給渲染器，因為它只在拖曳結束時重建輸出）；縮放方式與繪圖方式則在下次啟動、載入 `B130R.dll` 之前寫入 `ddraw.ini`。主畫面上 `0x40a970` 的對話框繪製另包一層，先填滿面板範圍，因此該畫面的面板不透明。CALL `0x408431` 的主畫面 wrapper 保留原 logo 與頁尾，在原有三個選項之外加入 LEVEL EDITOR 和 EXIT GAME。二十個經核對的啟動音效載入 CALL 原本呼叫 stdcall `0x40db50`，現在轉接至音效包路徑轉換器。原載入器仍保留。切換時透過 `0x40ddd0` 釋放二十個 slot，再重新載入，並透過 `0x40e3b0` 還原原有逐 slot 衰減值；ADJUST VOLUME 控制的 primary-buffer 音量保持原值。

cnc-ddraw：[v7.1.0.0 原始碼](https://github.com/FunkyFr3sh/cnc-ddraw/tree/v7.1.0.0)、[MIT 授權](https://github.com/FunkyFr3sh/cnc-ddraw/blob/v7.1.0.0/LICENSE)。建置工具下載其發行 DLL，並一併納入授權檔。

## 隔離執行探測

```powershell
python .\tests\verify_isolated.py --seconds 8 --play
```

探測預設使用 `bin`；`--source` 可選擇其他建置，`--work-dir` 可指定獨立測試目錄。它建立未顯示的 Win32 desktop，以靜音資產啟動經核對的修補副本，擷取索引 surface，讀取原影格歷史計數，最後透過主畫面 ESC 確認視窗離開。`--play` 提供行程內的私有游標座標與視窗訊息，進入第一關並跟隨球，之後透過 END GAME 返回。JSON 與 PNG 預設寫入 `obj/verify/gdi-v3/`；JSON 包含 EXE、DLL、設定及探測工具雜湊。Python 輸出圖片需要 Pillow。

這項測量涵蓋遊戲迴圈與索引畫面內容。前景滑鼠縮放、可聽音效與 GPU 呈現各有其執行驗證範圍。

在未顯示的桌面驗證音效切換：

```powershell
python .\tests\verify_sound_packs.py --work-dir .\obj\verify\sound-packs
```

探測建立保留原 WAV 格式與長度的靜音 PCM 副本，檢查載入 buffer 路徑與 slot 數、重複切換與按住行為、重啟後的設定保存、音量視窗及空音效包。工作目錄須尚未存在。報告分別記錄這些檢查與可聽輸出的驗證。

## 關卡編輯器

`editor.c` 負責編輯器 UI、EXE 相對的 `custom` 目錄、檔名選擇與試玩生命週期。畫布使用原有 15×26 格、32×16 cell 與圖集。串接的 WndProc 讓編輯器接收其所需滑鼠輸入。ESC 開啟試玩暫停選單、返回原有對話框與畫面，並在主畫面開啟離開確認。右鍵在選單中取消，在遊戲中維持發球，在編輯器中維持擦除。排行榜與名稱輸入使用 ESC 返回。編輯器操作提示持續顯示；錯誤與儲存成功使用模態提示。

影格 CALL `0x40900a` 分派至編輯器繪製或原有 `0x407fa0`。試玩呼叫 `0x4012d0` 初始化運行狀態，再替換全部 390 筆方塊資料，包括碎片、相鄰旗標與可破壞目標數。繪製 CALL `0x4081a6`、`0x40821d`、`0x408261`、`0x4082b1` 保留原遊戲繪製並附加試玩提示。試玩以 state 2 進入原 READY/GO，並保留 state 4/8 的結果動畫、音效與原 phase 非零時的點擊確認。過關 wrapper `0x408266` 暫將關卡時間設為 INT_MAX，使原排行掃描略過插入，隨後還原時間與名次。四個文字 CALL hook 替換結果提示，並在試玩期間略去紀錄專用標籤。自訂暫停選單凍結原影格，提供重試、返回編輯器與取消；重試先還原持久狀態快照，再重新開始。試玩返回或關窗時，還原排行榜、關卡時間與名次、總時間與排行、解鎖、關卡及模式。

`level_file.c` 提供交易式解析與驗證。檔案包含 `BLOCK130 LEVEL 1`，後接恰好 26 列、每列 15 個以空白分隔的整數。`-1` 為空格；支援圖集型別 `0..17`。至少需要一個可破壞方塊。接受 UTF-8 BOM 與 CRLF。儲存先在 `custom` 完整寫入暫存檔，再替換目的檔。

MSBuild 編譯 `obj/native/B130D.dll`，再將它與通過驗證的渲染器一起嵌入 Patcher。另一套開發流程由 `tools/build_compat.ps1` 將原始碼與 DLL 雜湊寫入 `obj/build-manifest.json`，供 `tools/build_patch.py` 複製 `obj/B130D.dll` 前核對。

```powershell
python .\tests\verify_editor.py --work-dir .\obj\verify\editor
```

編輯器探測檢查啟動建目錄、每種可選物件、擦除、儲存與取代、載入與無法讀取的檔案以空白關卡開啟、原生方塊記錄、發球、ESC 返回、過關與死亡返回，以及持久記憶體還原。測試以缺少音效資產保持靜音。`test_level_file.c` 另以標準 C 測試文字解析與輸出。

以靜音音效資料檢查主畫面與原有選單返回導覽：

```powershell
python .\tests\verify_navigation.py --work-dir .\obj\verify\navigation
```

輸入探測在測試行程中同時取代 GetCursorPos 與 SetCursorPos，讓原 READY、滑板與暫停游標定位使用私有測試座標。

## 共用對話框音效控制

`audio_controls.h` 讓 ADJUST VOLUME 與兩種暫停流程共用原圖集滑桿及 BGM/SE 開關。設定使用既有 Audio ini 區段中的 `BGM` 與 `SE`，預設為 1。slot 5 與 15–18 屬 BGM，其餘為 SE。原音量 hook 記住 secondary-buffer 衰減值，並在載入後套用；靜音使用 -10000，保留主音量與播放位置。

編輯器提示、瀏覽器與暫停面板各保存原 56-byte dialog record 的私有副本。同步轉接器保存原 slot，呼叫原 reset/draw/open/close helper，保留更新後的私有狀態，再還原 slot。關閉與載入在收合動畫完成後執行。試玩重試立即初始化 READY，並將收合中的面板交回原生 pause slot 2；返回編輯器則立即切換並播放原 change 音效。離開編輯器（MAIN MENU 或 ESC）會先顯示確認面板：關卡與上次儲存或載入相同時為 LEAVE EDITOR?，否則為 SAVE／DISCARD／CANCEL；修改旗標在格子變動時設定，儲存、載入或 NEW 成功時清除。NEW 與 LOAD 在清除或列出檔案前也經過同一面板。離開後會重設關卡、名稱、選取的磚塊與變體以及檔案清單。提示改為有標題的對話框（STAGE SAVED，或 SAVE／TEST／LOAD FAILED）並附兩行說明。試玩結果畫面不再接受點擊返回，按鍵會開啟暫停選單，且與原版一致，選單開啟時通關或失敗動畫仍繪製於背景。

TIME TRIAL 將單筆進度存於執行檔旁的 `block130-run.sav`。檔案含識別碼、版本、有效旗標、姓名、關卡、總時間、當關時間、各關時間與名次及總排名。進入 READY（狀態 2）、遊玩中關窗或選擇 END GAME 時存檔。已過關且還有下一關時，記錄下一關。進入結局（`0x10`）或選擇 RESTART 會將進度標為無效。

進入姓名輸入（`0x80`）前若有有效進度，程式會還原主畫面的階段與計時器，顯示 RESUME?。CONTINUE 重新初始化該關，再恢復當關與累計時間。RESTART 進入姓名輸入，CANCEL 返回模式選單。姓名輸入畫面的 `0x40848e` 呼叫會繪製 MAIN MENU，點選或按 ESC 即返回主畫面。`0x40b42a` 與 `0x40baf0` 將 OK 下移一列，讓四個項目等距排列。

每個暫停選單（一般、FREE MODE 關卡選擇、編輯器試玩）都有 ADJUST VOLUME 項目，在其前方開啟音量視窗（dialog slot 1，透過 `audio_volume_*` 共用）；子視窗關閉前暫停選單項目不回應滑鼠，ESC 或右鍵只關閉子視窗（`top_dialog` 在遊玩中也把 slot 1 視為最上層）。FREE MODE 關卡面板增高一列（高度 28），並修補 `0x40861e` 與 `0x408d76` 兩個列常數，使 CANCEL 下移一列，GOTO THIS STAGE、ADJUST VOLUME 與 CANCEL 等距；原列仍負責實際動作。主畫面包裝器在第 232–360 列繪製五個項目：GAME START、RANKING、LEVEL EDITOR、OPTIONS 與 EXIT GAME，後者開啟與 ESC 相同的確認視窗。

驗證 OPTIONS 面板、提示視窗與儲存的設定：

```powershell
python .\tests\verify_options.py --source .\obj\pkg_run
```

以靜音 PCM 資料驗證音效開關、原生 overlay 動畫及共用暫停控制：

```powershell
python .\tests\verify_dialog_audio.py --work-dir .\obj\verify\dialog-audio
```

探測透過 GetVolume 讀取實際 secondary-buffer 音量，並檢查編輯器面板動畫階段。主畫面離開確認使用相同原生動畫轉接器；YES 立即請求正常關窗流程，略過關閉音效與收合。

主畫面版本繪製 CALL `0x405dea` 使用原字型顯示 `Version 1.30 remaster`。原 EXE 與 HUD 版本字串維持 1.30。重複選擇物件會循環原生破損型別（0/1、2/3/4、7/8、10/11、16/17）；既有繪製與碰撞程式維持其耐久度。

## 專案配置與資料位置

| 路徑 | 用途 |
| --- | --- |
| `original/` | 本機保存的原始 EXE、資產與發行封存，Git 忽略 |
| `bin/` | 建置出的遊戲套件：執行檔、DLL、設定、`custom` 與 `wave`，Git 忽略 |
| `release/` | 單檔 Patcher 的輸出目錄，Git 忽略。 |
| `obj/` | MSBuild 將擴充 DLL 寫入 `native/`，相依套件解壓至 `deps/`。PowerShell 建置另在 `obj/` 產生 DLL 與 `build-manifest.json`。Git 忽略此目錄。 |
| `assets/wave/original/`、`assets/wave/arcade/` | 本機音效包，Git 忽略；`assets/arcade-wave-sources.json` 記錄 arcade 錄音來源 |
| `analysis/generated/` | `tools/Invoke-Recovery.ps1` 產生的資源與反編譯輸出，Git 忽略 |
| `toolchain.local/` | 恢復工具使用的本機 Ghidra、JDK 與 Python 函式庫 |

擴充層由 EXE 所在目錄定位 `wave`、`custom`、`block130-modern.ini` 與 `block130-run.sav`。原 `block130.dat`、`block130.sys` 以相對檔名依據行程目前工作目錄開啟。啟動時以遊戲目錄作為 CWD，可將這些檔案放在同一處。

[技術報告](TECHNICAL_REPORT_zh-TW.md) 與 [原始程式地圖](../analysis/SOURCE_MAP_zh-TW.md) 保存恢復與實作分析。
