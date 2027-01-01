# Omni Drive：接在 Vox AC4 前面的破音與殘響

訊號：吉他 → iD4 D.I. → MacBook（Omni Drive）→ iD4 Line Out 1 → AC4 的吉他輸入孔。
只做破音與殘響，沒有音箱與箱體模擬，那部分由 AC4 真機負責。

## 接線
- 線材：iD4 背面 Line Out 1（左）→ AC4 INPUT。建議中間加一顆被動式 re-amp box（有隔離變壓器），能把平衡線路訊號轉成吉他的準位與高阻抗，也能切斷接地迴路的嗡聲。Audient 官方也建議 re-amp 時使用。
- 想先試：可用一般 TS 導線直接接。iD4 滿刻度 12 dBu（約 4.4 V 峰值），比吉他大，但程式預設把輸出限制在 2.5 V 以下。風險主要是突然很大聲，不是燒壞音箱。
- 只能接 AC4 的「INPUT」。絕對不要把 AC4 的喇叭輸出接到 iD4，也不要讓 AC4 在沒接喇叭時開機。
- AC4 有功率衰減開關的款式（例如 AC4TV），在家可切到小功率，比較容易推出真空管破音。
- 有嗡聲時先拔掉 MacBook 充電器、只用電池；如果嗡聲消失，就是接地迴路，用 re-amp box 解決。
- 系統音效也會從 iD4 送進 AC4。到「系統設定 > 聲音」把輸出改成 MacBook 喇叭。

## 第一次使用
1. AC4 音量轉到 0。iD4 D.I. 增益最小，監聽混音轉到電腦（DAW）側。
2. 先不接吉他和 AC4。用一條導線，一頭插 iD4 背面 Line Out 1，另一頭插 iD4 正面 D.I. 孔，音量大旋鈕轉到最大，按 H 展開控制列，到「Settings」按「Calibrate + latency」。程式會量出真實往返延遲，並讓關掉破音時的音量等於吉他直插。用 re-amp box 時不要用這個功能，改用 re-amp box 的旋鈕，讓關掉破音時聽起來和直插一樣大聲。
3. 先把線從 D.I. 孔拔掉（否則發聲時會嘯叫），再接回 AC4 與吉他，把踏板上的 POWER 撥桿往上打開，再慢慢開 AC4 音量。

預設 96 kHz、緩衝 32 點。有爆音就把緩衝調到 64。空白鍵可開關破音。

## 破音：SL Drive
Xotic SL Drive，依 Aion FX 逆向線路圖 v1.1（2023-11-27）逐件建立。上方四個按鈕對應原機內部 DIP 開關的原廠建議設定：Super Bass、Lead/Bass、Super Lead、Super Lead+。原機運放型號被磨掉，這裡用 JRC4558（Aion FX 的推測）；輸出 JFET 隨耦級視為增益 1。

DRIVE 從 0 轉到 2 時音量會明顯變大，這是原電路的特性；先調 DRIVE，再用 LEVEL 調音量。LEVEL 5 約等於原音音量，往上最多 +20 dB，用來把 AC4 推進破音。

空白鍵（關閉破音）只關破音，殘響照常。

## 殘響
Spring、Plate、Hall，演算法與 Brit 800 相同（`dsp/Reverb.h`），接在破音之後、並聯加入，原音不會延遲。AC4 是單聲道，所以左右聲道混成一路。混合與長度依種類各自記住。

殘響在 AC4 前面，AC4 本身推到破音時，尾音會一起被壓縮和破掉而變糊。想要乾淨的殘響，就讓 AC4 保持乾淨、破音交給 SL Drive。

## 驗證
- `tests/drive_test.cpp`：穩定性、混疊、殘響、響度、延遲、輸出電壓上限。程式運算本身的延遲在 96 kHz 為 0.05 ms。
- `tests/drive_spice.py`：與 ngspice 跑同一份電路，16 種情境波形誤差都低於 −75 dB。這證明求解正確，不代表和任何一顆真實踏板相同。
- `tests/drive_demo.cpp`：用 AC30 模型暫代 AC4 產生試聽檔。
- 尚未做：iD4 實機延遲、接 AC4 的實際聽感。

## 介面（0.4.1，全英文）
- `app/PedalArt.h`：桌面、外殼、旋鈕、腳踏開關都由程式逐像素打光，沒有圖片素材；版面座標以 960×664 為基準，由 `Stage` 等比例放大，桌面鋪滿視窗。
- `app/Lettering.h`：面板字樣的外框資料（Racing Sans One、Barlow Semi Condensed，OFL 授權文字在 `assets/`）。
- 平常只顯示踏板。底部控制列（Presets、電平、Settings、Full screen）按 H 或滑鼠移動後出現的小箭頭展開；需要處理的訊息會在底部短暫浮出。
- POWER 撥桿：往上發聲，往下靜音，開啟 App 時一律靜音。
- 快速鍵：空白鍵開關破音、R 開關殘響、M 電源、H 控制列、F 全螢幕、Esc 收起或離開。
