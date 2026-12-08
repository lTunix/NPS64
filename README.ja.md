<p align="center">
  <a href="README.md"><img src="assets/readme/english.svg" alt="English" width="132" height="44"></a>
  <a href="README.es.md"><img src="assets/readme/spanish.svg" alt="Español" width="132" height="44"></a>
  <a href="README.ja.md"><img src="assets/readme/japanese.svg" alt="日本語" width="132" height="44"></a>
  <a href="README.fr.md"><img src="assets/readme/french.svg" alt="Français" width="132" height="44"></a>
  <a href="README.de.md"><img src="assets/readme/german.svg" alt="Deutsch" width="132" height="44"></a>
  <a href="README.pt.md"><img src="assets/readme/portuguese.svg" alt="Português" width="132" height="44"></a>
</p>

<p align="center"><img src="assets/readme-icon.jpeg" alt="NPS64 by lTunix" width="300"></p>

<h1 align="center">NPS64 by lTunix</h1>

<p align="center">Nintendo 64のゲームをPlayStation 4で未来へ。</p>

<p align="center">
  <a href="https://github.com/lTunix/NPS64/releases/latest"><img src="assets/readme/download-ja.svg" alt="最新PKGをダウンロード" height="44"></a>
  <a href="docs/RELEASE-00.77.md"><img src="assets/readme/notes-ja.svg" alt="リリースノート" height="44"></a>
  <a href="https://github.com/lTunix/NPS64/issues"><img src="assets/readme/issue-ja.svg" alt="問題を報告" height="44"></a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=XMVFTFEQKX8Q8"><img src="assets/readme/donate-ja.svg" alt="PayPalで寄付" height="44"></a>
</p>

<p align="center"><img src="assets/readme/features.svg" alt="PS4 · Vulkan · Native / 2x · 6 languages" width="672"></p>
<p align="center"><img src="assets/readme/pixel-signal.gif" alt="" width="880"></p>

**NPS64は開発中のアプリケーションです。** PS4でNintendo 64のゲームを楽しみ、ゲームの物語や世界、体験を未来に残すことを目指しています。互換性、性能、使いやすさは改善中です。一部のゲームでは不具合や速度低下が発生することがあります。

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## ダウンロード

**[最新リリースをダウンロード](https://github.com/lTunix/NPS64/releases/latest)** · [過去のリリース](https://github.com/lTunix/NPS64/releases)

**PKG**ファイルをダウンロードしてください。リンクは常に最新の公開リリースを開きます。開発中のため、テスト結果の報告が改善に役立ちます。

## 00.77の変更点

- 更新処理のスタック不足を修正。小さい入出力バッファと専用スタックを使用します。旧版が終了する場合は修正版PKGを手動でインストールしてください。
- Mupen64Plus-Next、Ari64、Vulkanを統合。PS4でConker’s Bad Fur Day、Army Men、Mario Tennisの大幅な性能改善を確認しました。
- HLEグラフィックスの非同期処理と、頂点変換・照明・三角形処理を最適化。CPU/GPU同期を維持します。
- VulkanライブラリはPS4で60 FPSを確認。積み重ねた3Dカートリッジ、N64本体、挿入アニメーション、ズーム、フェード、挿入音を追加。
- 英語（初期設定）、スペイン語、日本語、フランス語、ドイツ語、ブラジルポルトガル語に対応。
- ROM地域別のカバー取得、UTF-8ファイル名、代替カバーを改善。
- Mario Tennis VCの起動、SM64の実験的ワイド画面とステート復元、ポーズメニュー、GameShark処理を修正。[詳細](docs/RELEASE-00.77.md)。

### 残っている課題

長時間プレイと対応ゲームの検証を継続します。常時60 FPSは保証されません。

## はじめに

1. コミュニティ製アプリケーションを実行できるPS4にPKGをインストールします。
2. ご自身のNintendo 64のゲームを `/data/NPS64/games` にコピーします。
3. **NPS64 by lTunix**を開き、**X**でゲームを選びます。

対応形式は `.n64`、`.z64`、`.v64` です。ゲームは付属しません。ご自身が所有するコピーを使用してください。

カバー画像はLibretroからダウンロードされ、オフライン用に `/data/NPS64/covers` に保存されます。ROMの地域版に合わせ、日本、フランス、ドイツ、スペイン、ブラジルの画像も、用意されていれば選択します。メニューの言語とは独立しています。既知のROMヘッダーから、名前が変更されたファイルも識別できます。見つからない場合は、ゲームのファイル名の拡張子を `.png` に変えた名前で、最大1024 × 1024ピクセルのPNG画像を配置できます。

プレイ中は **L3 + R3** で一時停止メニューを開きます。ステートの保存・読込、表示設定の変更、ライブラリへの復帰が可能です。ライブラリの **Options** はアプリを終了し、ゲーム中はNintendo 64のStartボタンとして動作します。

Rumble Pak対応ゲームではコントローラーが振動します。初期設定では4人全員に有効です。一時停止メニューの**周辺機器**からRumble Pak、Memory Pak、なしを選択でき、設定は保存されます。一時停止やライブラリへの復帰時は振動が止まります。

## 言語

初期設定は**英語**です。**設定 → 言語**で **English / Español / 日本語 / Français / Deutsch / Português**（ブラジル）を選択できます。変更は即時に反映され、保存されます。既存の言語設定は保持されます。変更対象はNPS64のインターフェースであり、ROMの言語ではありません。00.76には6言語すべてが含まれます。

## 表示設定

ライブラリの**ゲーム設定**、またはプレイ中の **L3 + R3** から変更できます。設定はゲームごとに保存されます。

| 形式 | 動作 |
|---|---|
| **4:3** | 本来の画面比率。 |
| **16:9（引き伸ばし）** | 映像を横に伸ばして画面を満たします。 |
| **16:9 実験的** | ゲーム固有の投影パッチを適用して16:9で表示します。 |

実験的ワイド画面は **Super Mario 64 USA Rev 0** と **Super Smash Bros. USA Rev 0** に対応します。ROMヘッダーのCRC、地域、リビジョン、サイズを確認し、非対応版では選択肢をスキップします。チートとは独立した画面比率の項目から切り替えられ、ゲーム再開時に反映されます。一部の場面やHUDに表示上の問題が残る可能性があります。Ocarina of Timeは初期対応リストに含まれません。

内部解像度の**標準 / 2×**も一時停止メニューからROMを再読込せずに変更できます。初回の切り替えではGPUリソースの準備に少し時間がかかる場合があり、再開時に反映されます。

**描画距離**は全体設定で、**標準**と**拡張（実験的）**を選択できます。プレイ中のポーズメニューからも変更できます。最初のプロファイルは **Super Mario 64 USA Rev 0** のコイン群が生成・削除される距離のみを拡張します。他のオブジェクトや未対応ゲームには影響しません。この機能はPS4で動作確認済みです。

## チート（実験的）

Mupen64PlusのGameSharkデータベースを収録しています。ファイル名ではなくROMヘッダーのCRCと国コードから項目を選択します。ライブラリの**ゲーム設定 → チート**、または **L3 + R3** の**チート**を開いてください。**X**で切り替え、**L1/R1**でページ移動、**四角**ですべて無効、**丸**で戻ります。ゲーム中の **R2** は必要なコード用のGameSharkボタンです。

初期状態はすべて無効です。選択はROMごとに保存され、同じコードの派生版は同時に使用できません。最大32項目を有効にできます。パラメーター選択を含み、非対応形式や不正な形式の29項目を除外しています。一部はゲームの再起動が必要です。無効化しても、ゲームのセーブに記録された変更などをすべて元に戻せるとは限りません。ROMの言語やファイル自体は変更しません。

## 更新

起動時にGitHubの新リリースを確認します。更新がある場合は確認ダイアログを表示し、承認後に `/data/pkg` にダウンロードします。設定や一時停止メニューの**更新を確認**からも確認できます。進捗が表示され、ダウンロード完了後はPS4のパッケージインストーラーで手動インストールしてください。

## 主な機能

- [x] アンチエイリアス付き文字を使用したHDライブラリと一時停止メニュー。
- [x] カバー自動取得、オフラインキャッシュ、カスタムPNG。
- [x] `.n64`、`.z64`、`.v64`、最大4台のコントローラー。
- [x] Rumble Pak対応ゲームの振動をPS4で確認済み。Memory Pak、周辺機器なしも選択可能。
- [x] ゲームのセーブと、ゲームごとに8つのステートスロット。
- [x] 一時停止、ライブラリへの復帰、画面比率と映像フィルターの設定。
- [x] FPSと詳細情報の表示設定、ライブラリの設定画面。
- [x] 自動・手動更新確認と、検証済みPKGの `/data/pkg` へのダウンロード。
- [x] 実機PS4で検証したMesa RADVによるVulkan描画。
- [x] 標準 / 2×内部解像度の即時変更とゲーム別保存。
- [x] 対応ROM版向けの任意の実験的16:9。
- [x] 負荷の高いゲームでの互換性と性能の改善。

**00.70**以降の公開PKGはPS4で検証したVulkan描画を含み、滑らかさ、2×表示、音声の連続性を改善しています。性能はゲームや場面に依存し、常時60 FPSは保証されません。ライブラリとメニューは16:9です。ゲーム側の表示設定は別々に保存されます。

## 互換性: Majora’s Mask

PS4でのテストでは、**GameCube Collector’s Edition版のThe Legend of Zelda: Majora’s Mask**は、カートリッジ版よりも音声が遅く、歪みや途切れがあり、動作も滑らかではありませんでした。**通常のNintendo 64カートリッジ版を、ご自身で吸い出して使用することを推奨します。** 一般的な音声改善によってCollector’s Edition固有の問題が解決するとは限りません。



## Vulkanテスト版からの移行

**00.76はMupen64Plus-Nextを使用します。** 通常の`.srm`は同じ形式です。旧ParaLLElのステートはNextと互換性がありません。バックアップを残し、ゲーム内セーブから再開してください。テスト版フォルダーは自動移行されません。

00.70は元の **NPSX00064** アプリを更新し、`/data/NPS64/saves`、`/data/NPS64/settings.cfg`、`/data/NPS64/game-settings` を使用します。**NPSV00064** のテスト版は `vulkan-test-*` を使用していました。以前のセーブと設定は保持されますが、自動移行はされません。手動移動前に両方をバックアップし、アプリを終了してください。

## NPS64の改善に協力する

問題があれば、ゲーム名、NPS64のバージョン、発生内容を添えて [Issueを作成](https://github.com/lTunix/NPS64/issues) してください。画像や動画も役立ちます。

<p align="center"><img src="assets/readme/divider.svg" alt="" width="880"></p>

## 保存とコミュニティ

ゲームの保存には、プレイできる環境を残すことも含まれます。NPS64はコミュニティと共に成長するオープンなプロジェクトです。

**lTunix**が制作し、[クレジット](docs/CREDITS.md)に記載されたプロジェクトと貢献者の成果を利用しています。

[ライセンス](LICENSE) · [ソースコード](https://github.com/lTunix/NPS64)
