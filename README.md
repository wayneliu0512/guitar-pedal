# Brit 800：即時吉他音箱模擬

把吉他訊號從錄音介面送進來，即時模擬整台音箱的電路與箱體，再從錄音介面送出。

| 程式內名稱 | 依據 | 特色 | 旋鈕 |
|---|---|---|---|
| Brit 800 | Marshall JCM800 2203，100W，4×EL34 | 經典英式搖滾 | Presence、Bass、Middle、Treble、Master、Pre-amp |
| Deluxe 22 | Fender Deluxe Reverb AB763（Vibrato 聲道，不含殘響與顫音），2×6V6 | 乾淨、圓潤 | Volume、Treble、Bass |
| Top Boost 30 | Vox AC30 Top Boost，4×EL84 | 清亮、鈴聲般的高頻 | Volume、Treble、Bass、Cut |
| Dual Recto | Mesa/Boogie Dual Rectifier 紅色聲道 Modern，4×6L6，矽整流 | 厚重高增益 | Master、Presence、Bass、Mid、Treble、Gain |

Deluxe 與 AC30 真機沒有主音量，音量開大就會破音，響度請用「輸出音量」調整。每款會各自記住旋鈕、輸出音量與箱體。

## 殘響
| 種類 | 做法 | 長度範圍 |
|---|---|---|
| Spring | 三條彈簧的色散延遲迴圈，單聲道，有彈跳感 | 0.8–4.5 秒 |
| Plate | Dattorro（JAES 1997）殘響槽，立體聲 | 0.5–5 秒 |
| Hall | 早期反射加 16 線回授延遲網路，立體聲 | 1–8 秒 |

四款音箱都能用，接在箱體之後。原音直接輸出，殘響另外加上，所以不增加延遲。混合量與長度依種類各自記住。這三種是演算法殘響，不是特定機種的複製。

## 使用
1. 吉他插 iD4 的 D.I. 孔。增益從最小開始（最小時 12 dBu = 0 dBFS，此時「輸入微調 0 dB」最接近真機的輸入電壓）。如果加大介面增益 X dB，就把「輸入微調」調成 −X dB。
2. 在 iD4 把監聽混音轉到電腦（DAW）側，避免同時聽到未處理的原音。
3. 開啟 `dist/Brit 800.app`，允許麥克風權限，按「開始發聲」。
4. 預設 48 kHz、緩衝 32 點。有爆音就在「音訊設定」把緩衝調到 64。
5. 「測量延遲」：用線把 Line Out 1 接回 D.I. 孔，可測出真實往返延遲。

## 建置（Mac）
需要 Command Line Tools 與 cmake，執行 `./build_mac.command`。首次會下載 JUCE 9.0.7。

## 程式結構
| 檔案 | 內容 |
|---|---|
| `dsp/Amps.h` | 四款音箱的電路元件數值與接法：前級、音色網路、倒相、功率管、輸出變壓器、喇叭負載、負回授、電源下垂 |
| `dsp/Nodal.h` | 非線性電路求解器（梯形積分 + Newton） |
| `dsp/Tubes.h` | 12AX7（Dempwolf & Zölzer, DAFx-11）、功率管與 12AT7（Koren）真空管方程式 |
| `dsp/Oversampler.h` / `Cabinet.h` | 低延遲超取樣／零延遲箱體卷積 |
| `dsp/Reverb.h` | Spring、Plate、Hall 殘響 |
| `dsp/Engine.h` | 訊號鏈、噪音閘、旋鈕平滑、保護 |
| `app/Main.cpp` | 介面與音訊裝置 |
| `tests/` | 穩定性／效能測試、ngspice 對照、試聽檔產生器 |

## 準確度
- 接法與數值來源：2203 依 Marshall 原廠線路圖；Deluxe Reverb 依 Fender AB763 線路圖；AC30 依 Vox OS/065 與 OS/010 線路圖；Dual Rectifier 依流傳的重繪線路圖，可信度較前三款低。
- `tests/spice_compare.py`（2203）與 `tests/spice_amps.py`（其他三款）：另外撰寫 ngspice 網表跑同一份電路，15 種情境逐點比對，喇叭端波形誤差都在 -36 dB 以下。這證明求解器正確，不代表元件模型和真機完全相同。
- `tests/op_check.cpp`：靜態電壓對照線路圖標示值，並列出各款功率與運算量。Deluxe 部分電壓比圖面高約 5 到 15%，AC30 輸出約 40 W（標稱 30 W，此處為破音後數值）。
- `tests/spec_check.cpp` 對照 Marshall 1981 年規格表：10% 失真時約 165 W（規格 170 W）；115 W 時失真約 6%（規格 4%）；Middle 9.5 dB（9.5）、Treble 31 dB（35）、Bass 16 dB（15）、Presence 7.2 dB（6）；全開靈敏度 0.23 mV（0.15）。旋鈕範圍受其他旋鈕位置影響，規格表未註明條件，此處取最接近的條件。
- 線路圖沒有標示的部分（輸出變壓器、喇叭阻抗、電源內阻、偏壓）用典型值。箱體是合成響應。尚未與真機錄音比對。

## Omni Drive（破音與殘響）
接在真實音箱前面用的另一個程式，說明見 `pedal/README.md`。

## 授權
使用 JUCE（AGPLv3／商業雙授權）。自己使用沒問題；若要散布程式，需以 AGPLv3 公開原始碼或取得 JUCE 授權。文中品牌與型號為各所有人之商標，本程式與其無關。
