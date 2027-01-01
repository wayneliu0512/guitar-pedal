# Omni Drive：接在 Vox AC4 前面的萬用破音

訊號：吉他 → iD4 D.I. → MacBook（Omni Drive）→ iD4 Line Out 1 → AC4 的吉他輸入孔。
只做破音踏板，沒有音箱與箱體模擬，那部分由 AC4 真機負責。

## 接線
- 線材：iD4 背面 Line Out 1（左）→ AC4 INPUT。建議中間加一顆被動式 re-amp box（有隔離變壓器），能把平衡線路訊號轉成吉他的準位與高阻抗，也能切斷接地迴路的嗡聲。Audient 官方也建議 re-amp 時使用。
- 想先試：可用一般 TS 導線直接接。iD4 滿刻度 12 dBu（約 4.4 V 峰值），比吉他大，但程式預設把輸出限制在 2.5 V 以下。風險主要是突然很大聲，不是燒壞音箱。
- 只能接 AC4 的「INPUT」。絕對不要把 AC4 的喇叭輸出接到 iD4，也不要讓 AC4 在沒接喇叭時開機。
- AC4 有功率衰減開關的款式（例如 AC4TV），在家可切到小功率，比較容易推出真空管破音。
- 有嗡聲時先拔掉 MacBook 充電器、只用電池；如果嗡聲消失，就是接地迴路，用 re-amp box 解決。
- 系統音效也會從 iD4 送進 AC4。到「系統設定 > 聲音」把輸出改成 MacBook 喇叭。

## 第一次使用
1. AC4 音量轉到 0。iD4 D.I. 增益最小，監聽混音轉到電腦（DAW）側。
2. 先不接吉他和 AC4。用一條導線，一頭插 iD4 背面 Line Out 1，另一頭插 iD4 正面 D.I. 孔，音量大旋鈕轉到最大，按「校正與測延遲」。程式會量出真實往返延遲，並讓旁通音量等於吉他直插。用 re-amp box 時不要用這個功能，改用 re-amp box 的旋鈕，讓旁通聽起來和直插一樣大聲。
3. 先把線從 D.I. 孔拔掉（否則發聲時會嘯叫），再接回 AC4 與吉他，按「開始發聲」，再慢慢開 AC4 音量。

預設 96 kHz、緩衝 32 點。有爆音就把緩衝調到 64。空白鍵可切換旁通。

## 音色
| 音色 | 結構 | 適合 |
|---|---|---|
| Smooth | Tube Screamer 808 的削波級與音色級，另加 BODY 低頻支路 | 推真空管音箱、加厚主奏 |
| Open | 兩級低增益、軟削波串電阻（Bluesbreaker 類結構，數值自訂） | 單線圈、動態、乾淨增壓 |
| Stack | 高增益、不對稱硬削波（RAT／盒裝 Marshall 類結構，數值自訂） | 雙線圈搖滾節奏與主奏 |
| SL Drive | Xotic SL Drive，依 Aion FX 逆向線路圖 v1.1（2023-11-27）逐件建立 | Marshall Super Lead 風味 |

SL Drive 音色的 BODY 旋鈕會變成四段開關，對應原機內部 DIP 的原廠建議設定：Super Bass、Lead/Bass、Super Lead、Super Lead+。原機運放型號被磨掉，這裡用 JRC4558（Aion FX 的推測）；輸出 JFET 隨耦級視為增益 1。

LEVEL 5 約等於原音音量，往上最多 +20 dB，用來把 AC4 推進破音。

## 驗證
- `tests/drive_test.cpp`：穩定性、混疊（低於 −68 dB）、響度、延遲、輸出電壓上限。程式運算本身的延遲在 96 kHz 為 0.05 ms。
- `tests/drive_spice.py`：與 ngspice 跑同一份電路，16 種情境波形誤差都低於 −75 dB。這證明求解正確，不代表和任何一顆真實踏板相同。
- `tests/drive_demo.cpp`：用 AC30 模型暫代 AC4 產生試聽檔。
- 尚未做：iD4 實機延遲、接 AC4 的實際聽感。
