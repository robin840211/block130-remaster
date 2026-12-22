# BLOCK 1.30 原始程式還原

[English](SOURCE_MAP.md) | [繁體中文](SOURCE_MAP_zh-TW.md)

## 可使用的內容

`src/stage_loader.c` 是可獨立編譯的 C99 關卡載入模組，還原原程式的 50 關、每關 15×26 個儲存格、方塊種類、初始碰撞旗標與過關計數。`src/original_layout.h` 定義已確認的球與方塊記憶體排列。

`generated/stages.json` 可編輯關卡；`tools/recover_assets.py inject` 將關卡寫入另一個遊戲執行檔。原始程式的關卡上限為 50；增加關卡總數還需要修改程式中的上限及相關資料結構。

`generated/block130_decompiled.c` 保留 Ghidra 的完整 C 輸出；`generated/gameplay_decompiled.c` 收錄 44 個遊戲函數，套用根據位址與行為建立的名稱。這部分仍需補齊全域變數型別、DirectDraw 介面與 x87 計算表達式，才能形成可重建的完整遊戲專案。

## 重跑擷取與反編譯

以下指令均在專案根目錄執行。完整反編譯時，`Invoke-Recovery.ps1` 會讀取 `block130/block130.exe`。請將這份原版執行檔留在本機，避免加入版控。

```powershell
& .\tools\Invoke-Recovery.ps1
```

只擷取資源與關卡時，依原版檔案的位置擇一執行。第一行沿用上述目錄，第二行直接讀取 `original/` 中的原版。

```powershell
& .\tools\Invoke-Recovery.ps1 -AssetsOnly
python .\tools\recover_assets.py extract --exe .\original\block130.exe
```

PowerShell 腳本預設使用 `C:\Python38\python.exe`；可透過 `-Python` 指定。PE 資源處理使用 `tools/requirements.txt` 的 pefile。完整反編譯使用 `toolchain.local/recovery/ghidra/` 與 `toolchain.local/recovery/jdk/` 的可攜工具，也可用 `-GhidraHome`、`-JavaHome` 指定。

工具版本及下載位置：

- [Ghidra 11.4.2](https://github.com/NationalSecurityAgency/ghidra/releases/tag/Ghidra_11.4.2_build)，`ghidra_11.4.2_PUBLIC_20250826.zip`，SHA-256 `795a02076af16257bd6f3f4736c4fc152ce9ff1f95df35cd47e2adc086e037a6`。
- [Microsoft Build of OpenJDK 21 ZIP](https://aka.ms/download-jdk/microsoft-jdk-21-windows-x64.zip)，本次取得 `21.0.13.0.2+1`，ZIP SHA-256 `c5706a9cf482ef1a0622a86eea5b13d557b07f04554572af061e2d02b58c0f99`。

Ghidra 專案與工具鏈保存在專案根目錄的 `toolchain.local/recovery/`，由 Git 忽略；資源、圖集、關卡與反編譯產物由工具產生於 `generated/`，僅保留在本機，不納入版本控制。

## 編輯關卡並產生執行檔

編輯 `generated/stages.json` 的 `stages[].cells`。每關固定 26 列、每列 15 格，空格使用 `-1`，方塊代碼見下表。`occupied` 與 `clear_target_count` 由工具重新計算。

```powershell
C:\Python38\python.exe .\tools\recover_assets.py inject `
  .\analysis\generated\stages.json `
  --exe .\bin\block130.exe `
  --output .\analysis\generated\block130-custom-stages.exe
```

`--exe` 可指向原版或相容修正版。工具從輸入檔定位 `DATA` 資源，替換相同長度的資料並建立指定的輸出檔。啟動輸出檔時，同目錄放置該相容修正版所需的 DLL、設定與 `wave` 目錄。

只產生圖集：

```powershell
C:\Python38\python.exe .\tools\recover_assets.py pack `
  .\analysis\generated\stages.json `
  .\analysis\generated\DATA.bmp `
  .\analysis\generated\DATA-edited.bmp
```

## 編譯關卡模組

```text
cmake -S analysis -B analysis/build
cmake --build analysis/build
```

產物為 `block130_stage` 靜態函式庫與 `verify_stage_loader`。函式庫入口 `block130_load_stage` 接受原始 `RT_BITMAP` DIB 資料及 0–49 的關卡索引。

本次以 WSL GCC 的 C99、`-Wall -Wextra -Werror` 編譯，使用原始 `DATA` 驗證全部 50 關的 19,500 個儲存格、碰撞旗標與過關計數；結果保存在 `toolchain.local/recovery/stage-loader-verification.csv`。原始結構大小與欄位偏移由編譯期檢查驗證。JSON 回包 BMP 與原圖集逐位元組一致；原 JSON 回填 EXE 的 SHA-256 與原版完全一致。單一格修改只改變 `DATA` 範圍內的一個位元組。

## 原始檔與資源

原始 EXE 大小 `311296` bytes，SHA-256：

```text
1337d1dbb6ddace64d9b68193ce12f7f1f3b43140baf58b46804f145fbafd8ea
```

| 資源 | RVA | 檔案偏移 | 大小 | 格式 |
| --- | --- | --- | --- | --- |
| BITMAP | `0xbe140` | `119104` | `175144` | 640×272，8-bit DIB |
| DATA | `0xe8d68` | `294248` | `11528` | 161×136，4-bit DIB |
| Icon 1 | `0xeba70` | `305776` | `3240` | RT_ICON |
| ICON | `0xec718` | `309016` | `20` | RT_GROUP_ICON |

每筆資源的 SHA-256 與位址保存在 `generated/manifest.json`。

BITMAP 的透明色是**調色盤索引 71 (`0x47`)**，RGB 為 `(255,0,255)`。`0x402569` 設定色鍵上下界為 `0x47`，`0x402585` 呼叫 `SetColorKey(DDCKEY_SRCBLT=8)`；繪圖的 `BltFast` 使用 `0x11`，即來源色鍵加等待旗標。`BITMAP.rgba.png` 與 `BITMAP.alpha.png` 依原始像素索引輸出透明度，索引 71 的 113,204 個像素 alpha 為 0，其餘 60,876 個像素 alpha 為 255。原調色盤在 `BITMAP.bmp` 與 DIB 檔完整保留。

DATA 圖集橫向 10 關、縱向 5 關，每格圖集區塊 16×27 像素。關卡 `s`、列 `y`、欄 `x` 的樣本座標是：

```text
atlas_x = (s % 10) * 16 + 1 + x
atlas_y = (s / 10) * 27 + 1 + y
```

`s` 為 0–49，`x` 為 0–14，`y` 為 0–25。原始關卡合計 11,223 個非空格。

| RGB | 方塊代碼 | 初始過關計數 |
| --- | ---: | --- |
| `#FFFFFF` | -1 | 空格 |
| `#808000` | 0 | +1 |
| `#FFFF00` | 1 | +1 |
| `#0000FF` | 2 | +1 |
| `#808080` | 5 | +0 |
| `#FF0000` | 6 | +1 |
| `#FF00FF` | 7 | +1 |
| `#00FFFF` | 9 | +1 |
| `#000000` | 10 | +1 |
| `#800000` | 12 | +0 |
| `#000080` | 13 | +0 |
| `#008000` | 14 | +0 |
| `#00FF00` | 15 | +0 |
| `#C0C0C0` | 16 | +1 |

代碼來自 `0x401487..0x4016c7` 的 COLORREF 分支。表中 RGB 已轉為一般圖像使用的順序。

## 函式與全域資料位置

位址使用原 EXE 的 VA，image base 為 `0x400000`。

| 位址 | 角色 |
| --- | --- |
| `0x401000` | 初始影格時間記錄 |
| `0x401040` | 圖像與音效載入 |
| `0x4012d0` | 關卡初始化、方塊及碎片初始資料 |
| `0x401900` | 方塊、碎片與物件更新 |
| `0x402290` | DirectDraw 初始化 |
| `0x4023e0` | DirectDraw 資源釋放 |
| `0x402420` | 圖像載入到 surface、設定索引 71 色鍵 |
| `0x4025a0` | surface 恢復 |
| `0x4025f0`、`0x4026c0` | 字型繪製 |
| `0x4028e0` | 字串寬度 |
| `0x4029f0` | 滑板、球、重力與碰撞物理 |
| `0x4046a0` | 文字粒子資料產生 |
| `0x406c00` | 遊戲畫面繪製 |
| `0x407fa0` | 影格時間、狀態分派、繪製與 Flip |
| `0x4085d0` | 選關視窗與圖集預覽 |
| `0x408e40`、`0x408f00` | 視窗類別註冊與初始化 |
| `0x409030` | 視窗訊息、滑鼠、鍵盤與球發射 |
| `0x40cbd0`、`0x40cef0` | 設定與紀錄存檔、讀檔 |
| `0x40d880` | EZSound 初始化與後續音效函式區 |

| 位址 | 資料 |
| --- | --- |
| `0x421308` | 遊戲狀態；1 遊戲中、2 開始、4 過關、8 結束、0x10 ending、0x20 loading、0x40 menu |
| `0x425268` | 目前關卡，0–49 |
| `0x41d478` | 剩餘過關方塊數 |
| `0x4290d8` | 390 個方塊，stride `0x490` |
| `0x498444`、`0x498448` | 球數量、球陣列，stride `0x28` |
| `0x4b8fc8` | 可發射球的庫存；初始化為 10 |
| `0x41ce58` | 球半徑；初始化為 8 |
| `0x49d288`、`0x49d290` | 滑板 x（整數）、y（double） |
| `0x4290d0` | 左鍵按住狀態 |
| `0x4a15ec` | 滑板寬度單位；初始化為 6 |
| `0x498438` | 重力 double |
| `0x49d278` | 物理更新使用的 FPS |
| `0x428f60` | 前一影格 tick |
| `0x41ce50`、`0x49f6ac` | 2000 筆影格時間環形緩衝索引、資料 |
| `0x421310` | 計算出的 FPS double |

`0x407fa0` 在遊戲中每影格呼叫 `0x4029f0` 兩次，再執行 `0x401900`。`0x409030` 的球發射分支最多容納 500 個活動球；一般開局提供 10 次發射庫存。

## 反編譯品質

Ghidra 辨識 342 個函式，341 個成功輸出 C；44 個遊戲函式皆已輸出。唯一失敗為 CRT 數學區的 `0x4102e2`。77 個函式含 Ghidra 警告。`source-map.json` 保存逐函式位址、大小、名稱建議、警告與 x87 未解值數量；`functions.tsv`、`references.tsv` 保存函式與交叉參照。

完整遊戲重建仍需要還原跨函式的全域型別、修正浮點堆疊與編譯器 helper 的推論結果、以已確認介面取代 DirectDraw/DirectSound 間接呼叫，並接回原始狀態機、渲染與持久資料格式。遊戲物理中的 `extraout_ST*`、影格更新中的 `unaff_*` 為需要對照機器碼處理的部分。已完成的編譯與資料比對涵蓋獨立關卡模組；遊戲運行結果由相容修補的執行驗證另行記錄。
