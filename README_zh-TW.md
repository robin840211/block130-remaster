# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

**BLOCK 1.30** 的非官方修補與擴充。原作是 KENTA(22) 於 2000 年發布的 Windows 免費打磚塊遊戲。

遊戲本體仍由原版程式執行，本專案只在旁邊加上一個小型 DLL，讓它能在現在的 Windows 上正常運作，並補上幾項功能。**本 repo 不含原版遊戲的任何檔案，需自備原版並自行建置。**

## 與原版的差異

**可在現在的 Windows 上執行**

- 原本是 640×480、256 色全螢幕，改為可調整大小的 960×720 視窗。
- 在現代顯示驅動上顏色與文字描邊正確。
- 視窗關閉鈕與 Alt+F4 會像正常離開一樣儲存紀錄與設定。

**新增**

- **關卡編輯器**：位於主畫面。關卡存成 `custom` 內的 `.txt` 檔，可以分享。
- **TIME TRIAL 接續**：未完成的進度會被記住，下次可從到達的關卡接續（時間接續離開當下），或重新開始。
- **ESC 開啟暫停選單**：原版按 ESC 會直接結束程式。
- 主畫面的 **EXIT GAME**，離開前會確認。
- 選單中 **ESC 或右鍵返回**，輸入名稱頁面有 MAIN MENU。
- **BGM 與 SE 開關**，每個暫停選單都能調整音量。
- **三組音效包**（ORIGINAL、ARCADE 與 CUSTOM 資料夾），可在 OPTIONS 切換。CUSTOM 用來放自己的音效。

**維持不變**

- 物理、碰撞、道具、50 關內容與排行榜規則都由原版程式碼執行。
- `block130.dat` 與 `block130.sys` 格式不變，原有紀錄可直接沿用。

## 自行建置

需要：

- Windows
- Python 3
- Visual Studio 2022 或 Build Tools，並安裝「**使用 C++ 的桌面開發**」
- 自己的 BLOCK 1.30

1. 在 repo 根目錄建立 `original` 資料夾，把 `block130.exe` 放進去。必須是下面這個檔案，否則建置會停止：

   | | |
   | --- | --- |
   | 大小 | 311,296 bytes |
   | SHA-256 | `1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea` |

   原作當年以免費軟體壓縮檔 `block130.lzh`（2000 年 11 月）發布。作者網站（kusoge.net，更早位於 interq.or.jp）已不存在，本專案也無法提供該檔案；請在網頁典藏中尋找該網站的 BLOCK 下載頁，解壓縮後（7-Zip 可開啟 `.lzh`）用上面的數值核對。

2. 在 repo 根目錄用 PowerShell 執行：

   ```powershell
   & .\tools\build_compat.ps1
   python .\tools\build_patch.py
   ```

3. 執行 `bin\block130.exe`。

第二步會下載一次固定版本的 [cnc-ddraw](https://github.com/FunkyFr3sh/cnc-ddraw) v7.1.0.0 渲染器。重新建置會保留 `bin` 內的紀錄與設定。

### 音效（選用）

`block130.lzh` 壓縮檔內沒有音效，遊戲會播放玩家放進 `wave` 資料夾的 WAV 檔。作者的下載頁曾提供一組由 dorari 製作的選用音效檔（著作權屬於 dorari），後來某些轉載版本也附了自己的一組；本專案都不提供。沒有音效檔也能建置與遊玩，只是沒有聲音。

加入音效最簡單的方式，是把 WAV 檔放進 `bin\wave\custom`，再到 OPTIONS 選擇 **SOUND PACK: CUSTOM**。這個資料夾由建置時建立，重新建置不會覆蓋它。ORIGINAL 與 ARCADE 則是在建置時從 `assets\wave\original` 與 `assets\wave\arcade` 複製（有放檔案才會有）。缺少的檔案或資料夾會直接略過。

檔名固定為：`ball`、`bgm`、`big`、`block`、`block2`、`change`、`clear`、`close`、`ending`、`error`、`gameover`、`item`、`mugen`、`nameentry`、`open`、`pad`、`ranking`、`reverse`、`small`、`title`，副檔名皆為 `.wav`。

### 遇到問題時

| 問題 | 處理方式 |
| --- | --- |
| `SHA-256 does not match` | `block130.exe` 版本不同或被修改過，請使用未更動的 1.30 |
| `MSVC x86 tools not found` | 安裝「使用 C++ 的桌面開發」工作負載 |
| 畫面抖動或沒有畫面 | 把 `bin\ddraw.ini` 的 `renderer=opengl` 改成 `direct3d9` 或 `gdi` |

## 操作

| 操作 | 作用 |
| --- | --- |
| 移動滑鼠 | 移動板子 |
| 滑鼠右鍵 | 發球；在選單中返回 |
| 按住滑鼠左鍵 | 板子下沉，放開後彈起 |
| ESC | 遊玩中暫停；在選單中返回 |
| Ctrl+Tab | 讓滑鼠離開視窗 |

TIME TRIAL MODE 連續挑戰 50 關並計時，全部通過後解鎖可任意選關的 FREE MODE。在關卡編輯器中，左鍵繪製、右鍵清除、F5 試玩。

## 法律聲明

- 本專案為非官方的同好作品，與原作者無關。
- BLOCK 1.30 的著作權屬於 KENTA(22)，其音效處理使用 Styx 的 EZSound System。原作條款禁止散布程式的全部或一部分，因此**請勿分享原版檔案或建置完成的 `bin` 資料夾**。作者不支援經過修改的程式，請勿就本專案向作者提問。
- 作者網站上的選用音效檔著作權屬於 dorari。
- 本 repo 的程式碼與文件採用 [PolyForm Noncommercial License 1.0.0](LICENSE)：非商業用途可自由使用、修改與分享。
- cnc-ddraw 依其 MIT 授權使用，見 [LICENSES](LICENSES)。

若您擁有原作的權利，並希望這裡的內容修改或移除，請開 issue 告知。

## 延伸閱讀

- [實作說明](docs/BUILD_zh-TW.md)
- [技術報告](docs/TECHNICAL_REPORT_zh-TW.md)
