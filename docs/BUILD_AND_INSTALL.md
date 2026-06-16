# ビルド & 配置手順（Windows）

VHS フィルタプラグイン（`obs-toritan-vhs-filter`）を Windows でビルドし、OBS Studio に
導入するまでの手順。**実機（OBS 31.0.4 / Windows 11 / VS2022）で検証済み**の内容。

- 関連: [SPECIFICATION.md](SPECIFICATION.md)（仕様）、[../README.md](../README.md)（概要）

---

## 1. 前提環境

| 項目 | 要件 | 備考 |
|------|------|------|
| OS | 64bit Windows 10/11 | |
| Visual Studio | **2022 (v17)** | 「C++ によるデスクトップ開発」ワークロード |
| Windows SDK | インストール済みのもの | 実機では `10.0.26100` を使用 |
| CMake | **3.30 以上** | VS 同梱版でも単体版でも可 |
| ネットワーク | 必須 | 初回 configure で OBS 依存一式を自動DL（数百MB） |

> 依存関係（libobs / obs-deps / Qt6）は [`buildspec.json`](../buildspec.json) の定義に従い、
> CMake の configure 時に `.deps` へ自動ダウンロードされる。手動取得は不要。
> git リポジトリである必要はなく、`.github` も不要。

### Windows SDK バージョンの確認 / 調整

[`CMakePresets.json`](../CMakePresets.json) の `windows-x64` プリセットは
Windows SDK バージョンを固定している:

```json
"architecture": "x64,version=10.0.26100",
```

configure 時に次のエラーが出たら、**手元にインストールされている SDK と不一致**:

```
given platform specification with version=10.0.XXXXX field,
but no Windows SDK with that version was found.
```

対処（いずれか）:
- インストール済み SDK のバージョンを調べて `version=` を書き換える
  - 確認場所: `C:\Program Files (x86)\Windows Kits\10\Include\` 配下のフォルダ名
- または VS Installer から該当バージョンの Windows SDK を追加インストール
- バージョン固定をやめたい場合は `"x64"` のみにすると最新の SDK が使われる

---

## 2. ビルド

プロジェクトルート（`obsplugin-filter-vhs\`）で、**PowerShell** もしくは
**Developer Command Prompt for VS 2022** から実行する。

### 2.1 Configure（依存DL + VS ソリューション生成）

```powershell
cmake --preset windows-x64
```

初回はここで OBS 本体ソース・obs-deps・Qt6 を取得するため時間がかかる。
`build_x64\` が生成される。

> 設定をやり直す場合は `build_x64` を削除してから再実行する:
> `Remove-Item -Recurse -Force build_x64`

### 2.2 ビルド

```powershell
cmake --build --preset windows-x64 --config RelWithDebInfo
```

成果物: `build_x64\RelWithDebInfo\obs-toritan-vhs-filter.dll`

> `cmake --install ... --prefix release` で `release\` に配置用構造を作ることもできるが、
> install は**上書きのみで削除した古いファイルが残る**ため、配置元が古くなりがち。
> 本書では §3 のように **DLL は `build_x64` から、data は `data\` から直接コピー**する方法を推奨する。

---

## 3. OBS への配置

### ⚠️ 重要な前提（実機検証で判明）

**OBS 31 系（Windows・非ポータブル）は `%APPDATA%\obs-studio\plugins\` を
スキャンしない。** プラグインは必ず **OBS インストール先（Program Files）** に
置くこと。`%APPDATA%` 側に置いてもフィルタ一覧に出てこない。

配置先は他プラグインと同じく **dll と data が別ディレクトリに分かれる**:

| 置くもの | 配置先 |
|----------|--------|
| `obs-toritan-vhs-filter.dll` | `C:\Program Files\obs-studio\obs-plugins\64bit\`（共有・既存フォルダに追加） |
| `data\` の**中身**（effects / locale / presets） | `C:\Program Files\obs-studio\data\obs-plugins\obs-toritan-vhs-filter\`（**新規作成**） |

> `data` という名前のフォルダは作らず、その中身を `obs-toritan-vhs-filter\` 直下に置く点に注意。

> **⚠️ data フォルダ名は `obs-toritan-vhs-filter` と完全一致が必須。** OBS は「モジュール名
> （= dll のファイル名）」と同じ名前の data フォルダしか参照しない。1文字でも違う
> （例: `obs-vhs-filte` のように末尾が欠ける）と、シェーダもロケールも読めず、
> フィルタは素通し・ラベルがキー名のまま（`VHSFilterName` 等）になる。
> 手打ちでフォルダを作らず、下記スクリプトの `New-Item`/`Copy-Item` で生成すること。

### 3.1 配置（管理者 PowerShell）

Program Files への書き込みには管理者権限が必要。
**DLL は実行中の OBS にロックされるので、先に OBS を終了**してから実行すること。
スタートメニューで PowerShell を右クリック →「**管理者として実行**」し、以下を実行:

```powershell
$proj = "C:\Users\torit\Documents\github\obs\obs-plugins\obsplugin-filter-vhs"
$pf   = "C:\Program Files\obs-studio"
$data = "$pf\data\obs-plugins\obs-toritan-vhs-filter"

# DLL（ビルド出力から直接 / 全プラグイン共有の 64bit フォルダへ）
Copy-Item "$proj\build_x64\RelWithDebInfo\obs-toritan-vhs-filter.dll" "$pf\obs-plugins\64bit\" -Force

# data（ソースから直接 / フォルダ名は obs-toritan-vhs-filter 完全一致で新規作成）
New-Item -ItemType Directory -Force -Path "$data\effects", "$data\locale", "$data\presets" | Out-Null
Copy-Item "$proj\data\effects\*" "$data\effects\" -Force
Copy-Item "$proj\data\locale\*"  "$data\locale\"  -Force

Get-ChildItem -Recurse $data | Select-Object FullName
```

配置後の最終形:

```
C:\Program Files\obs-studio\obs-plugins\64bit\obs-toritan-vhs-filter.dll
C:\Program Files\obs-studio\data\obs-plugins\obs-toritan-vhs-filter\
  ├ effects\vhs.effect
  └ locale\en-US.ini, ja-JP.ini
```

> 反映する変更に応じて、必要なものだけコピーすれば速い:
> コード/プリセット変更 → DLL のみ ／ シェーダ変更 → `effects\` のみ ／ UI 文言変更 → `locale\` のみ。

### 3.2 動作確認

1. OBS を起動（DLL コピー時に終了していたものを開く）
2. 任意のソースを右クリック → **フィルタ**
3. 左下「**エフェクトフィルタ**」の **+** → **VHS フィルタ** が出れば成功
4. プリセット（ホームビデオ / 色あせたVHS / 古びたビデオ / 呪いのテープ）や、カスタム時のスライダー・
   「ランダムセット」「リセット」で効果を確認

---

## 4. 開発時の再ビルド・再配置

コード修正後は次を繰り返す（OBS を終了してから）:

```powershell
cmake --build --preset windows-x64 --config RelWithDebInfo
# 管理者 PowerShell で §3.1 の Copy-Item を再実行 → OBS 起動
```

> - **C コード/プリセット**を変えたら DLL の再ビルド＋コピーが必要。
> - **シェーダ（`data\effects\vhs.effect`）／ロケール（`data\locale\*.ini`）**はビルド不要。
>   ソースから配置先へ該当ファイルをコピーするだけで反映される。
> - DLL は OBS 実行中だと上書きできないので、必ず OBS を終了してからコピーする。

---

## 5. トラブルシューティング

ログ: `ヘルプ → ログファイル → 現在のログを表示`
（実体: `%APPDATA%\obs-studio\logs\<日時>.txt`）

| 症状 | 確認・対処 |
|------|-----------|
| フィルタ一覧に出ない | ログの「Loaded Modules」に `obs-toritan-vhs-filter.dll` があるか。無ければ配置先が Program Files になっているか確認（§3 の前提） |
| 出るが映像が出ない / 黒画面 | ログに `[vhs] failed to load effect ...` が無いか。シェーダのコンパイルエラーの可能性。`data\...\effects\vhs.effect` が配置されているか確認 |
| configure で SDK エラー | §1 の「Windows SDK バージョンの調整」参照 |
| `find_package(libobs)` 失敗 | configure（依存DL）が完了していない。ネットワークを確認し `build_x64` を消して再 configure |

---

## 6. 補足: 配布パッケージ

CI（GitHub Actions）では `.github/scripts/Build-Windows.ps1` /
`Package-Windows.ps1` によりインストーラ付きパッケージを生成できる
（本リポジトリでは `.github_original` に格納）。ローカル開発では §2〜§3 の
手順で十分。
