# BLOCK 1.30 remaster

[English](README.md) | [繁體中文](README_zh-TW.md)

開啟 `bin\block130.exe`。

遊戲以 960×720 視窗顯示，拖曳視窗邊緣可調整大小。

1. 選擇 **GAME START**。
2. 選擇 **TIME TRIAL MODE**。
3. 輸入名稱，再選擇 **START**。

| 操作 | 功能 |
| --- | --- |
| 移動滑鼠 | 左右移動滑板 |
| 滑鼠右鍵 | 發球 |
| 按住滑鼠左鍵 | 壓低滑板 |
| 放開滑鼠左鍵 | 彈起滑板 |
| 其他鍵盤按鍵 | 暫停 |
| Ctrl+Tab | 釋放滑鼠 |
| ESC | 遊玩時開啟暫停選單；選單中返回；主畫面開啟離開確認視窗 |
| 選單中按滑鼠右鍵 | 返回上一層 |

TIME TRIAL MODE 共 50 關，以總通關時間排名。完成全部關卡後可使用 FREE MODE 選關。

進行中的 TIME TRIAL 會記在遊戲旁的 `block130-run.sav`。每次開始一關時存檔，從 END GAME 離開或關閉視窗時也會再存一次。下次選擇 TIME TRIAL MODE 時會出現 **RESUME?** 視窗，顯示名稱、關卡、累計時間與該關已經過的時間：**CONTINUE** 從該關開頭重來，時間接續離開當下；**RESTART** 捨棄進度並進入輸入名稱；**CANCEL** 回到 MODE SELECT。通過全部 50 關即結束該次進度，只有通關才會進入排行榜；FREE MODE 不保留進度。

OPTIONS 可調整音量、重設紀錄、開關碎片效果與切換音效包。

**ADJUST VOLUME** 的音量條可拖曳調整，MIN 最小、MAX 最大。**BGM** 切換背景音樂，**SE** 切換音效；ON 開啟、OFF 關閉，選擇會自動儲存。所有 **PAUSE** 選單（一般遊玩、FREE MODE 關卡選擇與編輯器試玩）都有 **ADJUST VOLUME** 項目，開啟同一個視窗；ESC、右鍵或 **CLOSE** 回到暫停選單。

點選 **SOUND PACK** 可在 **ORIGINAL** 與 **ARCADE** 之間切換，立即套用並播放開場音效。選擇會自動儲存，初次啟動使用 ORIGINAL。

| 音效包 | 音效目錄 |
| --- | --- |
| ORIGINAL | `bin\wave\original` |
| ARCADE（公雞叫版本） | `bin\wave\arcade` |

## LEVEL EDITOR

從主畫面的 **LEVEL EDITOR** 進入。右側選擇物件，在格子內按住滑鼠左鍵放置，右鍵擦除。再次點選已選取的磚塊，可循環切換完整與碎裂版本；藍色磚塊有兩種碎裂階段。

| 操作 | 功能 |
| --- | --- |
| NEW | 建立空白關卡；目前關卡有未儲存的修改時會先詢問 |
| NAME | 點選後輸入檔名，可用英文字母、數字、底線與連字號，最多 24 字元 |
| SAVE | 儲存關卡；同名檔案會更新 |
| LOAD | 選擇已儲存的關卡，使用 PREV／NEXT 翻頁；內容無法讀取的檔案會以空白關卡開啟 |
| TEST／F5 | 試玩目前關卡 |
| 試玩時按 ESC | 開啟 TRY AGAIN／BACK TO EDITOR／CANCEL 選單 |
| MAIN MENU／編輯時按 ESC | 先詢問再回到主畫面 |

離開時一律先詢問；NEW 與 LOAD 在關卡有未儲存修改時也以同樣方式（SAVE、DISCARD、CANCEL）詢問，LOAD 在顯示清單前詢問，選定關卡之前不會取代目前內容。離開時，若關卡有未儲存的修改，**SAVE** 儲存後離開（儲存失敗時會顯示訊息並留在編輯器），**DISCARD** 不儲存直接離開，**CANCEL** 回到編輯器；沒有修改時則選 **YES** 或 **CANCEL**。離開後會清除關卡、名稱與選取的磚塊，下次進入是空白編輯器。

試玩以 READY／GO 開始，暫停選單後方會保留 READY 動畫。過關或用完球後會顯示結束動畫，停留在結果動畫，按 ESC 或任意鍵（滑鼠按鍵除外）開啟選單，避免連點時瞬間返回編輯。關卡至少需放置一個可破壞物件。

暫停選單的 **TRY AGAIN** 重新試玩，**BACK TO EDITOR** 返回編輯器，**CANCEL** 繼續試玩。ESC 或右鍵可關閉選單。

儲存成功與錯誤會跳出提示視窗，按 **OK**、ESC 或右鍵關閉。底部操作說明持續顯示。

主畫面的 **EXIT GAME** 項目或 ESC 會顯示 **EXIT GAME?**，選擇 **YES** 儲存紀錄並離開；**CANCEL**、ESC 或右鍵返回主畫面。

RANKING 按 ESC 回主畫面；輸入名稱時按 ESC 回主畫面，輸入名稱頁面也有作用相同的 **MAIN MENU** 項目。

自訂關卡存放於 `bin\custom`，啟動時會建立此資料夾。LOAD 只列出檔名僅含英文字母、數字、底線與連字號（最多 24 字元）的 `.txt` 檔，其他檔案不會顯示。分享時傳送對應的 `.txt` 檔，收件者放入自己的 `custom` 資料夾後即可從 LOAD 開啟。

| 畫面訊息 | 處理方式 |
| --- | --- |
| STAGE SAVED | 顯示檔名與存放位置，關閉提示後繼續編輯 |
| LOADED | 載入完成 |
| SAVE／TEST FAILED: NO BREAKABLE BLOCK | 加入可破壞的物件 |
| SAVE FAILED: THE NAME CANNOT BE USED | 更換檔名，例如 `my_level` |
| SAVE／LOAD FAILED: THE FILE COULD NOT BE WRITTEN／READ | 確認 `custom` 資料夾與檔案可讀寫 |
| THE CUSTOM FOLDER IS MISSING | 在遊戲目錄建立 `custom` 資料夾 |
