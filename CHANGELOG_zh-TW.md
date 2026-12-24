# 版本紀錄

[English](CHANGELOG.md) | [繁體中文](CHANGELOG_zh-TW.md)

每個項目記錄自上一個版本標籤以來的變更。第一個版本則與原版 BLOCK 1.30 比較。

## [v1.2.1](https://github.com/robin840211/block130-remaster/releases/tag/v1.2.1) — 2026-12-24

### 新增

- 輸入名稱頁面可以用鍵盤打字。Backspace 刪除一個字，Enter 開始遊戲。限制和用滑鼠時相同：最多 7 個字。

### 變更

- RESET YOUR DATA 也會清除 TIME TRIAL 的接續進度；先前不會動它。

## [v1.2.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.2.0) — 2026-12-24

### 新增

- OPTIONS 的 DISPLAY 可設定全螢幕、視窗大小、縮放方式與繪圖方式。全螢幕與視窗大小立即生效；縮放方式與繪圖方式在下次啟動時生效。
- OPTIONS 的 OTHER 可開關滑鼠移動訊息限制。
- DEFAULTS 可恢復預設設定。
- 排行榜與輸入名稱頁面可用滑鼠右鍵返回。

### 變更

- OPTIONS 分為 DISPLAY、SOUND 與 OTHER。音量、BGM、SE 與音效包直接放在 SOUND 內。
- OPTIONS 內的修改按 SAVE 後才會保存，有未儲存的修改時關閉會先詢問。暫停選單的 BGM 與 SE 仍是立即保存。
- DISPLAY BROKEN BLOCKS 改為 BREAK EFFECT 開關。
- 在遊戲內儲存的顯示設定存於 `block130-modern.ini`，更新後仍會保留。
- 排行榜頁面的 EXIT 改為 MAIN MENU。
- 主畫面的選單視窗不再透出後方文字。
- YES / CANCEL 與錯誤視窗的間距更平均。

### 修正

- 在關卡頁從 BUILT-IN 切回 CUSTOM，而 CUSTOM 的關卡較少時，遊戲會直接關閉。
- BUILT-IN 還沒有可列的關卡時，關卡頁會閃一下。
- RESET YOUR DATA 按 YES 後會關閉詢問視窗。原版會讓它留著。

## [v1.1.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.1.0) — 2026-12-24

### 新增

- 關卡頁會列出自訂關卡並顯示預覽，可直接遊玩、編輯或刪除。
- 可把內建關卡複製到編輯器當作範本。只列出通關過的關卡；FREE MODE 解鎖後列出全部 50 關。
- 編輯器可用 UNDO 或 Ctrl+Z 復原一筆。
- Alt+Enter 可切換無邊框全螢幕。

### 變更

- 視窗失去焦點時遊戲會暫停。
- 失去焦點，或拖動、調整視窗大小所耗的時間不再計入成績。
- 視窗會開在目前使用的螢幕，不再固定在主螢幕。
- 編輯器快速拖曳時不再漏格。
- SAVE 會蓋掉另一個關卡的檔案時先詢問。無法讀取的關卡檔會在遊玩或編輯時提示。
- 離開編輯器會回到關卡頁，只有未存檔的修改才會詢問。

### 修正

- 回報率很高的滑鼠可能拖慢每一幀。現在每幀只處理一個滑鼠移動訊息；在 `block130-modern.ini` 的 `[Input]` 設定 `LimitMouseMoves=0` 可關閉。

## [v1.0.0](https://github.com/robin840211/block130-remaster/releases/tag/v1.0.0) — 2026-12-22

### 新增

- 以獨立的 Windows Patcher 把 remaster 安裝到另一個資料夾。它會驗證你的原版執行檔，並可選用 ZIP 或資料夾形式的音效包。
- 在關卡編輯器中建立、儲存、分享並試玩自訂關卡。重複點選同一種磚塊可切換它的損壞狀態。
- 接續未完成的 TIME TRIAL。該關從頭開始，已經過的時間會保留。
- 在 OPTIONS 切換 ORIGINAL、ARCADE 與 CUSTOM 音效包。可從 OPTIONS 或任何暫停選單調整音量，並分別開關音樂與音效。

### 變更

- 改以可調整大小的視窗遊玩，預設 960 × 720，不再把桌面切換成 640 × 480。
- 遊玩中按 Esc 暫停，在選單中按 Esc 返回；右鍵也可在選單中返回。從主畫面離開時會先確認。
- 關閉視窗或按 Alt+F4 時會儲存紀錄與設定。

### 修正

- 修正在現代 Windows 上的黑畫面、圖案背景變紫色，以及文字描邊消失的問題。
