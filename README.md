# VHS フィルタ for OBS

OBS Studio 用の、単一フィルタ型 **VHS 風リアルタイムエフェクト**。映像ソースにフィルタを 1 つ
追加するだけで、色にじみ・解像度劣化・ジッター・ノイズ・スキャンライン・トラッキングノイズ・
グリッチなどをまとめて適用できます。GPU 処理でリアルタイム動作します。

- 作者: **@toritan**
- 対応: **Windows**（OBS 31.1.1 でビルド、OBS 30.0 以降で動作）
- 英語版 README: [README_en.md](README_en.md)
- 仕様: [docs/SPECIFICATION.md](docs/SPECIFICATION.md) ／ ビルド・導入: [docs/BUILD_AND_INSTALL.md](docs/BUILD_AND_INSTALL.md)

## 機能

単一フィルタ「VHS フィルタ」で、個別に ON/OFF できる以下のエフェクトを提供します。

| セクション | エフェクト |
|-----------|-----------|
| 解像度 | 横解像度の劣化 + 横ブラー |
| 色にじみ | クロマブリード（YIQ ベースの色のにじみ・横ずれ） |
| 揺れ | ラインジッター、フレームジッター（常時の細かい揺れ + 不定期の大ブレ） |
| ノイズ | ランダムノイズ、スキャンライン（太さ可変） |
| VHS エフェクト | 画面下部のトラッキングノイズ帯、確率発生のグリッチ |
| 色調整 | 明度 / コントラスト / 彩度 |

**全体強度**ですべての効果をまとめて調整でき、**0 にすると完全に元映像へ戻ります**（パススルー）。

## 使い方

1. ソースを右クリック →「**フィルタ**」
2. 「**エフェクトフィルタ**」の「**+**」→「**VHS フィルタ**」を追加
3. **プリセット**を選ぶ。細かく調整したい場合はドロップダウンで「**カスタム**」を選択

### 操作モデル

- **プリセット選択中**: スライダーは非表示（プリセットを選ぶだけのシンプル表示）
- **カスタム選択中**: 全スライダーと 2 つのボタンが表示され、自由に編集できます
  - **ランダムセット**: 控えめ寄り中心に、たまに大胆な VHS 風の見た目をランダム生成（連打で探せます）
  - **リセット**: すべて中立値に戻し、各エフェクトを ON にした「まっさらな」状態へ（実質パススルー）

### プリセット

組込: **ホームビデオ**（軽い）/ **色あせたVHS**（標準・既定）/ **古びたビデオ**（強い）/ **呪いのテープ**（ホラー演出）。

`data/presets/` に JSON を置けば独自プリセットを追加できます:

```json
{
  "name": "My Preset",
  "parameters": { "chroma_offset": 0.6, "noise_amount": 0.2 }
}
```

## ビルド & 導入（Windows）

```powershell
cmake --preset windows-x64
cmake --build --preset windows-x64 --config RelWithDebInfo
```

ビルドした `obs-toritan-vhs-filter.dll` と `data/` を OBS のインストール先に配置します。

> **配置場所に注意**: OBS 31（Windows）はプラグインを OBS インストール先から読み込みます。
> `%APPDATA%\obs-studio\plugins\` は走査されません。
> DLL → `C:\Program Files\obs-studio\obs-plugins\64bit\`、
> data → `C:\Program Files\obs-studio\data\obs-plugins\obs-toritan-vhs-filter\`。

検証済みの詳細手順（SDK バージョン対応、管理者 PowerShell でのコピー等）は
**[docs/BUILD_AND_INSTALL.md](docs/BUILD_AND_INSTALL.md)** を参照してください。

## 構成

```
src/plugin-main.c        モジュールエントリ（フィルタ登録・プリセット読込）
src/vhs-filter.c/.h      obs_source_info：ライフサイクル / 2 パス描画 / UI
src/vhs-params.c/.h      パラメータ定義テーブル（既定値・UI・シェーダ束縛を駆動）
src/vhs-presets.c/.h     プリセット（組込 + ユーザー JSON）
data/effects/vhs.effect  シェーダ（PreProcess / MainProcess の 2 technique）
data/locale/*.ini        UI 文言（ja-JP / en-US）
```

描画は 2 パス GPU 処理です（Pass1: 解像度劣化・色にじみ → 中間テクスチャ、Pass2: 揺れ・ノイズ・
スキャンライン・トラッキング・グリッチ・色調整 → 出力）。詳細は仕様書 §5 を参照。

## ライセンス

GPL-2.0-or-later（`LICENSE` 参照）。

## 免責

個人が趣味で制作したものです。**無保証・サポート対応なし**（issue/要望に応じられないことがあります）。自己責任でご利用ください。
