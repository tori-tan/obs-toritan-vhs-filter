# OBS VHS フィルタプラグイン 仕様書

> 本書は実装済みの最終状態を反映した仕様書である。初期メモ（`docs/design_instructions.txt`）を起点に、
> 実機検証を経て確定した内容を記載する。

- 対象プロジェクト: `obsplugin-filter-vhs`
- プラグイン名（内部 ID）: `obs-toritan-vhs-filter` ／ 表示名: `VHS Filter`（日本語 UI: 「VHS フィルタ」）
- 作者: `@toritan`
- 対象 OBS: ビルド対象 31.1.1 ／ 最低動作バージョン **OBS 30.0**
- 対応プラットフォーム: **Windows のみ**
- 文書バージョン: 2.0
- 最終更新: 2026-06-15

---

## 1. 目的

OBS Studio 上で動作する**単一フィルタ型**の VHS 風リアルタイムエフェクト。映像ソースに 1 つフィルタを
追加するだけで、色にじみ・解像度劣化・歪み・ノイズ等の VHS 風処理をまとめて適用できる。GPU ベースで
1080p/60fps のリアルタイム動作を前提とする。

---

## 2. アーキテクチャ

```
VHSFilter (obs_source_info, id="toritan_vhs_filter", FILTER/VIDEO)
 ├ ParameterManager  … パラメータ定義テーブル（src/vhs-params.c）
 ├ PresetManager     … 組込プリセット + ユーザー JSON（src/vhs-presets.c）
 ├ RenderPipeline    … 2 パス描画（src/vhs-filter.c）
 │   ├ Pass1 (PreProcess)  … 横解像度劣化 / クロマブリード
 │   └ Pass2 (MainProcess) … ジッター / ノイズ / スキャンライン / トラッキング / グリッチ / 色調整
 └ Shader (.effect)  … data/effects/vhs.effect（HLSL ライク、D3D/OpenGL 両対応）
```

| ファイル | 役割 |
|---------|------|
| `src/plugin-main.c` | モジュールエントリ。プリセット読込・フィルタ登録・RNG シード |
| `src/vhs-filter.c/.h` | `obs_source_info` 実装、2 パス描画、プロパティ UI |
| `src/vhs-params.c/.h` | 全パラメータを 1 テーブルで定義（デフォルト/UI/シェーダ束縛を駆動） |
| `src/vhs-presets.c/.h` | 組込プリセット・ユーザー JSON 読込・適用 |
| `data/effects/vhs.effect` | シェーダ（technique `PreProcess` / `MainProcess`） |
| `data/locale/*.ini` | UI 文言（en-US / ja-JP） |
| `data/presets/*.json` | ユーザー追加プリセット（任意） |

---

## 3. エフェクト機能

各エフェクトは有効化チェック（`*_enable`）と固有パラメータを持つ。全エフェクトはグローバルの
**全体強度 `intensity` に乗算される**（§5.3）。

| 分類 | エフェクト | パス |
|------|-----------|------|
| 解像度 | 横解像度劣化 + 横ブラー | Pass1 |
| 色にじみ | クロマブリード（YIQ ベース、横ずらし + にじみ） | Pass1 |
| 揺れ | ラインジッター（行単位横揺れ） | Pass2 |
| 揺れ | フレームジッター（全体揺れ + 不定期の大ブレ） | Pass2 |
| ノイズ | ランダムノイズ | Pass2 |
| ノイズ | スキャンライン（太さ可変） | Pass2 |
| VHS | トラッキングノイズ（画面下部の帯） | Pass2 |
| VHS | グリッチ（確率発生の横ずれ） | Pass2 |
| 色 | 明度・コントラスト・彩度 | Pass2 |

---

## 4. パラメータ定義

> 型・範囲・既定値はパラメータテーブル（`src/vhs-params.c`）に一致。`*_enable` は bool。

### 4.1 全体（Global セクション）
| キー | 型 | 範囲 | 既定 | 説明 |
|------|----|------|------|------|
| `intensity` | float | 0.0–1.0 | 1.0 | 全エフェクトに乗算される全体強度。**0 で完全パススルー** |

### 4.2 解像度（Resolution）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `resolution_enable` | bool | — | true |
| `resolution_scale_x` | float | 0.1–1.0 | 0.5 |
| `blur_strength` | float | 0.0–1.0 | 0.3 |

### 4.3 色にじみ（Chroma）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `chroma_enable` | bool | — | true |
| `chroma_offset` | float | 0.0–1.0 | 0.4 |
| `chroma_blur` | float | 0.0–1.0 | 0.5 |

> `chroma_blur = 0` で**にじみ 0px**（無処理）。`chroma_offset = 0` と併せれば、有効化していても素通し。

### 4.4 揺れ（Jitter）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `line_jitter_enable` | bool | — | true |
| `line_jitter_strength` | float | 0.0–1.0 | 0.3 |
| `line_jitter_speed` | float | 0.0–10.0 | 2.0 |
| `frame_jitter_enable` | bool | — | false |
| `frame_jitter_strength` | float | 0.0–1.0 | 0.2 |
| `frame_jitter_jump` | float | 0.0–1.0 | 0.3 |

> フレームジッターは「常時の細かい揺れ」＋「`frame_jitter_jump` の確率で起こる縦方向の大ブレ」の二段構成。

### 4.5 ノイズ（Noise）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `noise_enable` | bool | — | true |
| `noise_amount` | float | 0.0–1.0 | 0.2 |
| `noise_speed` | float | 0.0–10.0 | 5.0 |
| `scanline_enable` | bool | — | true |
| `scanline_strength` | float | 0.0–1.0 | 0.3 |
| `scanline_size` | float | 0.0–10.0 | 2.5 |

> `scanline_size` はスキャンライン 1 本の太さ(px)。周期 = 2×size。0 付近は内部で 0.1px にクランプ。

### 4.6 VHS エフェクト（VHS Effects）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `tracking_enable` | bool | — | true |
| `tracking_noise_strength` | float | 0.0–1.0 | 0.6 |
| `tracking_height` | float | 0.0–0.5 | 0.1 |
| `glitch_enable` | bool | — | true |
| `glitch_probability` | float | 0.0–1.0 | 0.2 |
| `glitch_strength` | float | 0.0–1.0 | 0.5 |

> 内部で発生率は `glitch_probability × 0.5` にスケール（スライダー 1.0 ＝ 実発生率 0.5）。

### 4.7 色調整（Color）
| キー | 型 | 範囲 | 既定 |
|------|----|------|------|
| `color_enable` | bool | — | true |
| `brightness` | float | -1.0–1.0 | 0.0 |
| `contrast` | float | 0.0–2.0 | 1.0 |
| `saturation` | float | 0.0–2.0 | 0.9 |

### 4.8 詳細設定（Advanced）
| キー | 型 | 範囲 | 既定 | 説明 |
|------|----|------|------|------|
| `seed` | float | 0.0–1.0 | 0.0 | 乱数パターンの種。強さは不変。複数ソースで同期させない用途。通常変更不要（UI 最下部・ツールチップ付き） |

---

## 5. 描画処理

### 5.1 2 パス構成
- **Pass1（PreProcess）**: フィルタ対象を中間テクスチャ（`gs_texrender`）へ描画しつつ、横解像度劣化・
  クロマブリードを適用。
- **Pass2（MainProcess）**: 中間テクスチャに対し、フレーム/ラインジッター・グリッチ・ノイズ・
  トラッキングノイズ・スキャンライン・色調整を適用して出力。

### 5.2 シェーダ入力
`image`（元映像/Pass1 出力）、`uv_size`（px）、`elapsed`（経過秒、`video_tick` で累積）、各パラメータ uniform。
`*_enable` は CPU 側で 0.0/1.0 の float として渡す。

### 5.3 実装ルール
- 分岐（`if`）は使わず `lerp`/`step`/`saturate` で代替。
- `*_enable` と `intensity` を乗算してゲート（**全エフェクトが intensity に連動**。色調整・クロマ含む）。
  → `intensity = 0` で全効果が無効＝**完全パススルー**。
- ノイズは疑似乱数 `frac(sin(dot(...)))`（`seed` を加算）。
- `chroma_blur = 0` のとき `step()` でブラー半径を 0 にゲートし、完全無処理化。

---

## 6. プリセット

### 6.1 仕様
- プリセットは内部 ID（ASCII）で保存し、表示名はロケールで多言語化（MSVC の文字コード問題回避）。
- `Custom` は「ユーザーが手動編集中」を表すセンチネル（`__custom__`）。
- **新規追加フィルタの既定プリセットは `ntsc_mid`（色あせたVHS）**。
- ユーザー追加プリセットは `data/presets/*.json` を起動時に読込（形式 §6.3）。

### 6.2 組込プリセット（4 種）

| 内部 ID | 表示名(ja / en) | 方向性 |
|---------|----------------|--------|
| `ntsc_weak`   | ホームビデオ / Home Video      | 軽い劣化。常用向け（グリッチ無し） |
| `ntsc_mid`    | 色あせたVHS / Faded VHS        | 標準的な VHS（既定） |
| `ntsc_strong` | 古びたビデオ / Worn-Out Tape   | 強い劣化・発掘テープ感 |
| `horror`      | 呪いのテープ / Cursed Tape     | 中をベースに不定期の大ブレ＋グリッチ、暗め低彩度 |

主要値（抜粋。完全な値は `src/vhs-presets.c`）:

| パラメータ | 弱 | 中 | 強 | ホラー |
|-----------|----|----|----|--------|
| resolution_scale_x | 0.70 | 0.45 | 0.20 | 0.45 |
| blur_strength | 0.20 | 0.35 | 0.50 | 0.35 |
| chroma_offset / blur | 0.25/0.30 | 0.45/0.50 | 0.65/0.65 | 0.45/0.50 |
| line_jitter_strength | 0.02 | 0.04 | 0.06 | 0.04 |
| frame_jitter (en/str/jump) | off | on/0.06/0.30 | on/0.10/0.50 | on/0.06/0.40 |
| noise_amount | 0.08 | 0.18 | 0.30 | 0.18 |
| scanline_strength / size | 0.30/2.0 | 0.55/2.5 | 1.00/3.0 | 0.55/2.5 |
| tracking_noise_strength | 0.10 | 0.18 | 0.25 | 0.18 |
| glitch (en/prob/str) | off | on/0.10/0.02 | on/0.20/0.02 | on/0.18/0.45 |
| brightness/contrast/saturation | 0.06/1.15/0.93 | 0.12/1.35/0.87 | 0.20/1.60/0.80 | 0.05/1.40/0.70 |

### 6.3 ユーザープリセット JSON 形式
```json
{
  "name": "My Preset",
  "parameters": { "chroma_offset": 0.6, "noise_amount": 0.2 }
}
```
- 未知のキーは無視（警告ログ）。不正な JSON はスキップ。

---

## 7. UI 仕様

### 7.1 操作モデル（プリセット主導）
- 先頭に **プリセット ドロップダウン**（Custom + 組込 + ユーザー定義）。
- **名前付きプリセット選択中**: 全パラメータセクションと操作ボタンを**非表示**。画面はドロップダウンのみ。
- **「カスタム」選択時**: 全セクションと「ランダムセット」「リセット」ボタンを**表示**し編集可能。
  直前のプリセット値を引き継ぐ（リセットしない）。
- 編集はカスタム時のみ可能なため、編集中に UI が再構築されずスライダー操作が途切れない。

> 補足: OBS のスライダーは `enabled=false` でも操作可能なため、ロックは「セクション非表示」で実現。

### 7.2 ボタン（カスタム時のみ表示）
- **ランダムセット**: 解像度・色にじみ・揺れ・ノイズ・VHS のスライダーを**全域**から、各パラメータの
  中立値（リセット値）付近を重くした**三角分布**でランダム化（普段は控えめ・たまに大胆）。対象効果は
  有効化。全体強度は 1.0 に、色調整は中立にリセット。ノイズシードは据え置き。
- **リセット**: 全パラメータを中立値（強度系=0、intensity/横解像度/コントラスト/彩度=1.0）に戻し、
  **全エフェクトの有効化を ON**。映像は実質パススルーだが、スライダーを上げれば即反映できる「まっさら」状態。

### 7.3 セクション順
全体 → 解像度 → 色にじみ → 揺れ → ノイズ → VHS エフェクト → 色調整 → 詳細設定。
各セクションは折りたたみ可能（`obs_properties_add_group`）。多言語は `data/locale/*.ini`。

---

## 8. 非機能要件
- 1080p/60fps でリアルタイム動作。GPU 負荷優先、CPU 側は uniform 更新のみ。
- OBS 初心者でも扱える UI（プリセット選択 / ランダム / リセットで概ね完結）。
- 新エフェクト・新プリセット追加が容易（テーブル駆動・JSON 追加）。
- 外部依存は最小限（libobs のみ。JSON は `obs_data`）。

---

## 9. 制約事項
- OBS API（libobs）準拠。ビルド対象 OBS 31.1.1、最低動作 OBS 30.0。
- **Windows のみ**。Shader Model 4.0 以上想定。
- C ソースは ASCII のみ（MSVC の文字化け回避。日本語表示はロケール ini で実現）。

---

## 10. 成果物
- プラグインバイナリ（`obs-toritan-vhs-filter.dll`、Windows）
- ソースコード一式
- プリセット（組込 4 種、ユーザー追加用 JSON 対応）
- README（日本語 `README.md` / 英語 `README_en.md`）、本仕様書、ビルド/配置手順（`docs/BUILD_AND_INSTALL.md`）
