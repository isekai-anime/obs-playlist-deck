# Playlist Deck 開発引き継ぎ（2026-12-08 JST）

新しいチャットは最初にこのファイルを読み、製品ブランチと実機成功版を区別する。敬語を使用。個別修正積み上げ方式。対象 OBS 33.0.3、ベース Playlist Deck 1.4.2、テスト先 C:\OBS_Isekai_Mix1、ZIP保存先 E:\Downloads。

## 現在地点
- R61: 実機成功報告あり（高さ固定）。過去履歴上のビルド番号 48043061609（GitHub再照合未実施）。
- R62 FontRounding: 最新候補。製品ブランチ r62-font-rounding、GitHubで確認した先端 SHA 170ce578ffd498eb83c9fb69428a3ffeb8ddc2f0。
- 過去チャットではR62 Windowsビルド成功、ZIPと更新コマンド提示済み。2026-12-08 22:13頃の比較評価はPotPlayerと一致（数字高さ12px、幅60px、行高ほぼ一致）。元画像・ユーザーの最終成功承認は未取得。2026-12-08 ユーザーが完成を明示。R62を実機成功済み正式正本と確定。
- ZIP: PlaylistDeck-R62-FontRounding-Windows.zip
- 過去回答記載の外側SHA256: 58B6F01DAC60E4EA1CE3B4C055FDD5C6883BDFF0F58B43588704029B1949A618（実Artifactとの照合未実施）。
- R62ビルド番号・Artifact ID・更新コマンド全文は未取得。コミット指定のworkflow_dispatch照会は空。推測で補わない。
- 全体進捗率・前回比: 固定母数未取得につき未確定。
- r62-playlist-font-size の約12%拡大案は不採用。R62はQt 13px丸めの約2.56%補正。Segoe UI Symbol Regular、診断9.75pt/13px、DPR1.25。
- 次の作業: 完成済みR62を他のPlaylist Deck導入済みOBSへ配布。再ビルド不要。MIX1は適用済み。稼働中のOBSは個別終了後に更新、設定・プレイリスト保持。

## 維持する成果
過去チャット報告: R59 Loop位置残差0.08画面px（許容0.5）、歯車0.5px、虫眼鏡0px、見切れ・青色表示遅延改善。R60 一時停止中シーク映像更新成功、Yadif維持。R61 高さ固定成功。元証拠は再取得未了。
OBS標準メディアソース、チャプター自動スキップ/マーカー、再生位置・ファイル名記録、音声分離/ミュート、背景のみ透過、表示操作系、外部ファイル追加順序、重複追加防止設定、スナップフィット・Deck間吸着を保護。個別の最新実機確認状況が不明なものは成功と断定しない。
残存候補: スナップ精度、Deck間吸着の最終状況、重複防止設定の最終確認、再生時間取得、コピー貼付最下部追加、日本語音声優先、右クリックメニュー、並べ替え・選択、最適化。最新状態未照合のため再実装禁止。動画プレビューは凍結方針、R21専用エンジン保留・資産維持。

## 開発・配布手順
ユーザー指定箇所だけを最新成功正本から必要最小限修正。独立した指定済み修正はまとめてよい。R番号別ブランチ、既存Windowsワークフロー、依存関係/Qt/キャッシュ/並列2/時間制限を維持。mainを正本とみなさない。成功ブランチを上書きしない。対象SHA固定、ユーザーにRun workflowリンク提示、手動実行のみ。無断起動禁止。
「やれ」=指定修正実装登録、「実行した」=実行確認、「終わった」=結果/Artifact確認とZIP・コマンド提示、「OK/成功」=対象の実機確認・正本確定。
成功ビルド時に直接ZIPリンク・正確なファイル名・外側SHA256・一行PowerShell全文・成功表示・実機確認項目・次回予定を同時提示。
既存成功コマンドを流用しバージョン等のみ変更。全文は現時点未取得。外側/内側ZIP SHA照合、収録2 DLL一致、MIX1終了確認、DLL/言語バックアップ、更新後SHA照合、失敗復元、一時ファイル後処理、成功表示必須。他OBS・設定・プレイリスト変更禁止。
安全条件: プレビュー子プロセス256MB/2.5秒、空き2GB以上、デコード1スレッド、同時1プロセス、OBS間多重防止、Job Object、残留防止、無制限再試行/キャッシュ禁止。最新実ソースと承認記録なしに緩和しない。
報告は案件/版、全体進捗太バー・前回比、対象細バー、実修正、検証、成果物・コマンド、未確認、次回予定。根拠のない進捗/PASS禁止。

## このファイルの維持
handoverブランチは記録専用で製品正本ではない。今後、実機成功時や候補提供時にこのファイルの該当箇所を更新し、再取得で確認する。未取得事項は取得できた時点で追記。別の管理システムを作らない。新規チャットで全文を読み、実ソース・ビルド・実機結果を照合して続行する。


## R62配布・R63修正候補（追記）
R62の実際のWindowsビルド対象SHAは 7cb65aec128cbb4ead1ab94266d58f7099fd0a31（R61高さ固定を維持）。以前記載の170ce578は途中コミット。正式正本は7cb65aec。MIX1実機成功、異世界新作表示成功、異世界ロング・OBS_PlaylistDeck・OBS_MainBackupはDLL/言語配置とSHA照合成功、起動未確認。MIX2・コナン・OBS_UpdateBackupは起動中につき更新保留。異世界新作本番・予備の保存済みキー一致、通常版旧OBSの異世界新作キー修正は旧OBS終了後に保留。認証情報は記録しない。
R62右クリックのDeck間コピー貼り付けはユーザー成功報告あり、Ctrl+C失敗。ソース調査でCtrl+C/V未実装と貼り付け時重複防止漏れを確認。ユーザー承認によりR63で修正。製品SHA 441fcb69777e7bfe918007d20f4910c1fc176115、ブランチ r63-clipboard-shortcuts、ワークフローコミット 515f9b78873acf6860cfc822f1b587b32e06aa6e。既存r62-windows.ymlを同名のまま専用ブランチで流用、製品SHA固定、手動dispatchのみ、35分/並列2維持。R63は未ビルド・未実機確認、R62正本を上書きしない。検索欄のテキスト操作はリスト限定イベント処理で保護。既存右クリック・最下部追加・メタデータ・Undoを維持。次: ユーザー手動Run workflow（既存R62 Windows画面でr63-clipboard-shortcuts選択）、結果確認・ZIP提供・成功済み方式によるMIX1限定実機確認。

## 最新状態：R63 ビルド・別OBS間実機確認成功
Windows Run 48079550399 成功、Artifact 16176218362、ZIP PlaylistDeck-R63-Windows.zip、外側SHA256 6A8394A3CC95FCC9AF2AE78C3A88AF5EB29CF39109E9CFA422D53F54B7BFBC72。既存回帰試験・Windowsビルド・パッケージ照合成功。MIX1と異世界ロングへR63適用。ユーザーがMIX1のCtrl+C→ロングのCtrl+Vの成功を報告。以前のMIX1→異世界新作での失敗は貼付先がR62だったことと整合し、R63同士では再現せず。今回の別OBS間操作は合格。その他の項目はユーザー『多分OK』との暫定報告（重複ON/OFF・検索欄などの個別確証なし）。R63を最新の動作確認済み候補として維持し、全条件の正式認定と本番配布は別途確認。R64不要。配信中環境は停止・変更しない。残りのR63適用対象は異世界新作、MIX2、コナン、OBS_UpdateBackup、OBS_PlaylistDeck、OBS_MainBackup。R62以前の正本・バックアップ維持。

## R63本番配布進捗
ユーザー実行結果: OBS_Isekai_New、OBS_MainBackup、OBS_PlaylistDeckのR63更新・SHA照合成功。MIX1・Longと合わせ5/8環境配置済み。Mix2・Conan・UpdateBackupは起動中でスキップ。異世界新作は予備→本番への切替前にServiceMatch/ServerMatch/TypeMatch/StreamKeyMatch全Trueを確認し、ユーザーがR63本番配信成功を報告。次は配信・録画していないことを確認後にUpdateBackupを終了し、既存R63一括更新コマンドを再利用。配信中の本番は維持。旧通常版の異世界新作キー修正は保留。MainBackup/PlaylistDeckの起動確認は未実施。

## 最優先訂正：R63フォント回帰・R64復旧候補
R62の正式実機成功品は R62-FontRounding、Run 48064267565、workflow .github/workflows/r62-font-rounding-windows.yml、製品SHA 170ce578ffd498eb83c9fb69428a3ffeb8ddc2f0。過去記載の7cb65aecを正式正本とした判断は誤りで撤回。7cb65aecは不採用12%拡大版で、R63にその回帰が混入した。R63コピー成功は維持するが正式正本としては不採用。R64は正しい170ce578を親としR63の成功済みクリップボード処理のみ移植。製品SHA 28760c1387f2f4f776da8937fce876198227167f、ブランチ r64-font-clipboard、ワークフローコミット 118090c617102ea18f7f1539b5aae7d6ff8de850。ItemDelegate完全一致、移植逆差分で元R62完全一致、R63コピー/貼付/キー処理完全一致、高さ固定保持を静的比較で確認。既存FontRoundingワークフローを同名パスで再利用し製品SHA固定。実行は手動のみ。R64ビルド・実機未確認。異世界新作のR63配信は維持し、他のR63配布中止。R64成功後にMIX1とLong等の非配信環境でフォント・別OBS間コピー両方を確認してから配布。

## R64正式正本確定・配布段階へ移行
R64 Windows Run 48086732348 成功、既存再生回帰・編集ガード・全既存テスト・ビルド・パッケージ照合成功。Artifact 16179786950 PlaylistDeck-R64-Windows、751595 bytes、ZIP SHA256 8E6DC67085304A66555F4F0C04733D8CA8F9F50F6C2C7B532C017A1BD0D37DBB。製品SHA 28760c1387f2f4f776da8937fce876198227167f。E:\Downloads にDL済み。MIX1・Long更新成功、PotPlayerとの比較画像でフォント復旧を確認し、ユーザーが別OBS間Ctrl+C/V確認成功を報告。今回修正の正式正本をR64とする。全環境適用2/8。残りNew・MainBackup・PlaylistDeck・UpdateBackup・Mix2・Conan。現在配信中のOBSは停止せず、非稼働環境から既存更新方式で適用する。個別の重複ON/OFF等の全実機機能確認および実負荷測定は未確認であり、全機能実機PASSとはしない。追加開発不要。

## 最新状態：R77正式配布・R78テーマ対応候補（2026/12/09）
この節を過去の版・配布情報より優先する。R77製品SHA 0317d1f595556fb378494448f2d8e6784d398194、ビルドSHA 5ff4536b9a716dd04a3efbb951c6824407bdf215、Run 48199157805、Artifact 16236070438、PlaylistDeck-R77-Windows.zip、外側SHA256 43E8D6CF0E3E469D7C26182DD49765A8364DCA239D364BD5B20EE6478F767FCE、適用DLL SHA256 A4B6B5C9297830D84D0FC41BDC521BC5701A2A195DE7236E8D5EFBD27A311167。R77上段余白は実機画像にてユーザー承認。R73通常Windowsパスの英字大小・区切り正規化、R74青通知、R75文字拡大、R76中太字およびR71の無効スキャン待機データ解放を維持。R70状態取得効率化維持。R76スキャンの個別実機確認は「多分問題ない」との暫定運用許容。長期安定性・メモリ/CPU削減量は未測定。
R77配布5/8: OBS_UpdateBackup（UI確認済み）、OBS_Isekai_Long、OBS_Isekai_Mix1、OBS_MainBackup、OBS_PlaylistDeck（後4環境はDLL照合済み、個別起動未確認）。未更新: OBS_Isekai_New、OBS_Isekai_Mix2、OBS_Conan（稼働終了後に更新）。サブPC RYZEN3700X、E:\Downloads、検証 C:\OBS_UpdateBackup。通常インストールOBSおよびVaughn用は対象外。CLaunch本番5・予備5・メイン代替1、予備共通本体をプロファイル別起動、Launch-OBSBackup.ps1対応 Conan=0 New=1 Long=2 Mix1=3 Mix2=4、各ボタン参照先とOBS_PlaylistDeck用途は未照合。配布率は製品進捗と区別する。
R78候補: ユーザーがOBSテーマ・スタイル追従改善を承認。R77を親とし src/plugin/PlaylistDock.cpp のみ変更。既存applyTheme/retintIconsを維持、明示パレットの上段ラベルと更新リンクを再配色、ライトテーマ時の浮動リスト背景をBaseにする（ダーク時RGB68,70,72維持）、終了/未構築時のapplyThemeを回避。黒タイトルバー・独自リストフォント・R77余白・青通知・透過方式は無変更。OBS側のフォントサイズ/密度/スタイルによる全ウィジェット寸法の不変性は未検証。製品SHA f926d9ff4d2618e6e5fcea83e2150693e36fd8cb、ビルドSHA d7f002302cbc71ef594d9c30a81ec5e0e1601638、手動workflow .github/workflows/r78-windows.yml。未ビルド・未実機。次はユーザー手動ビルド、結果確認、予備OBSのみ更新、ダーク/ライト切替と復帰時の文字・アイコン・透過・余白確認。配信中のOBSに触れない。R77正式版は維持。更新コマンド全文は既存チャット記録にあり、本追記への転記は未完了。

## R78テーマ対応候補更新（2026/12/09）
前記R78候補を更新。製品SHA d53fe7bd5dce05ab422b236d1201f92807e8381e、ビルドSHA 471e9afbd5a3f6bb800e722c3c693d3b2fbd404d。公式OBS 33.0.3のYami.obtと6種ovt、OBSApp_Themes.cpp、OBSBasic.cpp、Appearance設定、frontend APIを調査済み。適用済みQPalette Window/Baseの組合せで標準6スタイルの公式ドック背景色に対応し未知のテーマはBaseへフォールバック。OBS_FRONTEND_EVENT_THEME_CHANGEDで既存配色更新を実行、Qt中間イベントからの重複更新およびモデル再構築を除去。浮動タイトル、スライダー、配信状態の配色変更。R77寸法・透過・通知を維持する意図。テーマ切替、文字色、寸法、実行時挙動は未検証。ビルド手動のみ。R77正式配布は5/8のまま。次はR78最新ワークフローを手動実行し、予備OBSのみで検証。

## R78再ビルド成功（2026/12/09）
初回Run 48208008403は旧QEvent::PaletteChangeを要求する既存ソースガード1件で失敗（205/206）。製品実装を変更せずtests/test_dock_behavior.cppのテーマ検査を公式イベント経路・再配色・不要な再構築/スキャンなしの検査へ更新。候補SHA 13bca0eaa444abb6d9794ce07520de781f2cbb9a、workflow SHA 504408d149cc63dc21d002ee1c1e3e32f757346c、再Run 48208611161成功。全既存試験、再生回帰、編集ガード、Windowsビルド、パッケージ照合成功。Artifact 16240055200、PlaylistDeck-R78-Windows.zip、790852 bytes、外側SHA256 1819A5CA37E5235114D58965625E0AF88FCD823B94E6D5812BCDB3857F0029C1。取得期限2026-12-16 01:56:16 UTC。予備OBSのみ既存更新方式で適用予定、実機未確認。本番R77を維持。まずDefault/Lightの配色、余白、透過、切替を確認後に他4スタイルを確認。DLLハッシュ未取得。更新コマンドは開発チャットに提示済みだが本ファイルへの全文転記未完了。

## R79候補（2026/12/09）
R78を予備OBSへ適用、DLL SHA256 B625C733D942A4A3F9D41A08677D9C31E800B50706B328B52E7A8D02019866C9（配置先で取得）。CLaunch経由では本番Mix2が二重起動し古いUIを表示、予備OBSの直接起動でR78現行UIを確認。CLaunch参照先は未照合。Default/Light/Acri/Classic/Grey/Rachni全6スタイルの画像確認済み、タイトル配色追従は良好、Default/Light/Classicでプレイリスト名末尾見切れ、Acri透過スライダー低視認性。動作・透過操作は未確認。R79はユーザー承認の左55:右45（stretch 11:9）とAcriスライダー強調色#569CFFのみ修正。R77余白、上下左右マージン、各spacing、固定高さ、両BOX最小幅64は静的差分一致確認。総幅変更なしを意図するが実機未確認。製品SHA 428813ae44baae15c6d7cfa650654f7c0e3b1557、workflow SHA fd7d01b5dd46c7b2fa7e5e7bc84eeea830acf016、手動 .github/workflows/r79-windows.yml。未ビルド。R77正式版保持。次は手動ビルド→予備OBSのみ更新→直接起動・名前表示と余白・横幅・Acriスライダー確認。配信中OBSに触れない。

## R79ビルド成功（2026/12/09）
Run 48212361908、workflow SHA fd7d01b5dd46c7b2fa7e5e7bc84eeea830acf016、製品SHA 428813ae44baae15c6d7cfa650654f7c0e3b1557。全既存試験・再生回帰・編集ガード・Windowsビルド・パッケージ照合成功。Artifact 16240992931、PlaylistDeck-R79-Windows.zip、790941 bytes、外側SHA256 F04245484B81BC55E2D95C489E71FE3C78512F40370A4EED926FBADAA91569C4、取得期限2026-12-16 02:23:50 UTC。予備OBSのみ更新予定、DLLハッシュ・実機未確認。直接起動時は対象OBSの二重起動を防止する。Defaultで文字見切れ・7箇所の余白・総幅確認後、他スタイルおよびAcriスライダーを確認。R77正式版は維持。更新コマンド全文は開発チャットに提示、本ファイルへの転記未完了。

## R79ユーザー承認（2026/12/09）
予備OBS直接起動後、Default/Light/Classic/Acriの実機画像でプレイリスト名末尾表示、上段余白の見た目、総幅維持、Acri透過スライダー視認性改善を確認。Grey/Rachniと透過操作の確認依頼にユーザー『OKだな』と回答。今回指定修正の承認としてR79を最新承認版とするが、残りの個別詳細PASS・長時間安定性は断定しない。R79配布は予備OBSのみユーザー起動報告、DLL実測ハッシュ未取得。本番等への追加適用は未実施。R77復元資産保持。追加開発・再ビルド不要。次はユーザー指定に従い停止済み対象への配布。CLaunch参照先未照合。

## 確定実機構成・CLaunch登録正本（2026/12/09）
本節は過去の未照合記載を supersede する。ユーザー提示の実機CLaunch.ini抜粋、Launch-OBSBackup.ps1全文、OBSフォルダ存在・DLL存在結果に基づく。サブPC RYZEN3700X、E:\Downloads。CLaunch本体 C:\Program Files\CLaunch\CLaunch.exe、設定 C:\Program Files\CLaunch\Data\Ryzen 3700X2\CLaunch.ini。OBS本番5、予備5、メイン代替1の主要11ボタンについて登録照合済み。
本番は Name / Position / File の順:
異・新作 / 9 / C:\OBS_Isekai_New\bin\64bit\obs64.exe
異・ロング / 10 / C:\OBS_Isekai_Long\bin\64bit\obs64.exe
異・色々1 / 11 / C:\OBS_Isekai_Mix1\bin\64bit\obs64.exe
異・色々2 / 12 / C:\OBS_Isekai_Mix2\bin\64bit\obs64.exe
コナン / 13 / C:\OBS_Conan\bin\64bit\obs64.exe
本番5およびメイン代替の引数は --portable --multi --disable-updater、Directory は各exe所在bin\64bit。
予備は本番と同名。File=C:\Windows\System32\WindowsPowerShell\v1.0\powershell.exe、Directory=C:\OBS_UpdateBackup、Parameter=-NoProfile -ExecutionPolicy Bypass -File "C:\OBS_UpdateBackup\Launch-OBSBackup.ps1" -Slot <Slot>。Position / Slot: 27 New、28 Long、29 Mix1、30 Mix2、31 Conan。5ボタン共通本体 C:\OBS_UpdateBackup\bin\64bit\obs64.exe。
メイン代替 Name=メイン代替、File=C:\OBS_MainBackup\bin\64bit\obs64.exe、Directory=C:\OBS_MainBackup\bin\64bit、引数は前述。Position未取得。
予備スクリプト現物2957 bytes、Slot必須 ValidateSet Conan/New/Long/Mix1/Mix2。Local\OBS_UpdateBackup_Launch MutexのWaitOne(0)、ホスト名確認、exe存在確認、同一exeの既存プロセス拒否、profile/basic.ini・scene JSON存在確認、library.jsonの5プレイリスト数確認。Slot / Profile・ProfileDir / SceneCollection / active index / map第三値（現コード未使用）: Conan / コナン２ / コナン / 0 / 790; New / 異世界新作 / 異世界新作 / 1 / 31; Long / 異世界ロング / 異世界ロング / 2 / 381; Mix1 / 異世界色々１ / 異世界アニメ MIX1 / 3 / 353; Mix2 / 異世界色々２ / 異世界アニメ MIX2 / 4 / 330。config\obs-studio\user.ini の Profile,ProfileDir,SceneCollection,SceneCollectionFile を各1箇所置換し、plugin_config\obs-playlist-deck\library.json の先頭active値のみ置換・JSON照合。各.launch.bakを保存、UTF8 BOMなし書き込み、共通exeを --portable --multi --disable-updater で起動、書き込み/Start-Process例外時復元、finally Mutex解放。起動後の全機能・並行競合防止を保証するものではない。
今後予備Mix2のプロファイル指定起動には、停止済み・対象確認後に & 'C:\OBS_UpdateBackup\Launch-OBSBackup.ps1' -Slot Mix2 を使用（CLaunchと同じ既存処理）。単純直接起動は現在保存済みprofileを使うためSlot指定と混同しない。起動前に対象exeの実行パス照合、起動後に実プロセスパスを確認。本番と予備で同名なので名称だけで案内しない。実機登録自体に本番/予備の取り違えは見つからず、先日の誤起動時に実際にどのボタンを押したかは未確認。
その他の登録: Name=obs64(ポータブル)、File=C:\OBS_PlaylistDeck\bin\64bit\obs64.exe、Parameter=--portable --multi、Directory=C:\OBS_PlaylistDeck\bin\64bit。存在・登録確認済みだが日常用途未確定。通常インストールOBS、OBS_vaughn、Downloads内OBS31.0.4の登録も存在（配布対象外）。PotPlayerのコナンボタンはOBSではない。
配布固定母数8: OBS_Isekai_New/Long/Mix1/Mix2、OBS_Conan、OBS_UpdateBackup、OBS_MainBackup、OBS_PlaylistDeck。全8のbin\64bit\obs64.exeとobs-plugins\64bit\obs-playlist-deck.dll存在確認済み。OBS_PlaylistDeck_PluginBackupは両方なし、OBS_vaughnはexeありDLLなし、対象外。確認時点の起動: New PID23640、Conan21772、Mix2 20804と16688（後者は誤起動の可能性、配信録画状態未確認）、UpdateBackup11976、通常版1668/9280。Long/Mix1/MainBackup/PlaylistDeckは当時停止。PID・稼働状態は変動情報、再利用せず更新直前再取得。二重起動解消は配信録画状態・対象ウィンドウを確実に識別してからユーザー操作で行う。調査では設定変更・終了・起動なし。R79配布の次は停止対象のハッシュ照合付き更新。前回提示の一括更新コマンドは実行報告未取得。CLaunch全設定・認証情報・非関連登録は転記しない。

## R79正式配布 5/8（2026/12/09）
ユーザーの一括更新実行結果: R79 DLL SHA256 D6AD2ADFB1F3ECA8760B6DA7A7CBB4C537135195C8782E11ED0670CA3E7CD0E5。UPDATE SUCCESS: OBS_Isekai_Long、OBS_Isekai_Mix1、OBS_MainBackup、OBS_PlaylistDeck。ALREADY R79: OBS_UpdateBackup。SKIP RUNNING: OBS_Isekai_New、OBS_Isekai_Mix2、OBS_Conan。全5環境の配置ファイルSHA照合成功、配布率5/8=62.5%。新規4環境の起動確認未実施。予備は先の実機承認あり。残り3環境は通常運用で停止した時点に更新し、配信録画を中断しない。過去PIDは流用しない。R79再生記録機能は製品SHA 428813ae44baae15c6d7cfa650654f7c0e3b1557のPlaylistDock.cpp、SettingsStore.cpp、SettingsDialog.cppで確認済み。10秒周期、ファイル名/パス/位置ms/総時間ms/記録日時をlast-playback.jsonに最大32KBのアトミック書き込み。設定画面で閲覧。異常終了後の実機保持は未確認、意図的フリーズ試験不要。
成功済み一括更新PowerShell全文（RYZEN3700X、E:\Downloads、起動中除外、8本体固定、実行中に別途OBSを起動しない）:
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3700X'){throw 'Wrong PC'}; $z='E:\Downloads\PlaylistDeck-R79-Windows.zip'; if((Get-FileHash -LiteralPath $z).Hash -ne 'F04245484B81BC55E2D95C489E71FE3C78512F40370A4EED926FBADAA91569C4'){throw 'ZIP SHA256 mismatch'}; $roots=@('OBS_Isekai_New','OBS_Isekai_Long','OBS_Isekai_Mix1','OBS_Isekai_Mix2','OBS_Conan','OBS_MainBackup','OBS_PlaylistDeck','OBS_UpdateBackup'); $t=Join-Path 'E:\Downloads' ('R79_Temp_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'E:\Downloads' ('BeforeR79_'+(Get-Date -Format 'yyyyMMdd_HHmmssfff')); try{Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; $h=((Get-Content -LiteralPath "$t\outer\SHA256.txt" -Raw).Trim() -split '\s+')[0]; if((Get-FileHash -LiteralPath $i).Hash -ne $h){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh=(Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash; if($dh -ne (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); Write-Host "R79 DLL SHA256: $dh"; foreach($n in $roots){$r="C:\$n"; if(!(Test-Path -LiteralPath "$r\$d")){Write-Host "SKIP MISSING: $n" -ForegroundColor Yellow; continue}; if(@($files | Where-Object {$q=Join-Path $r $_.Relative; !(Test-Path -LiteralPath $q) -or (Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $_.Source).Hash}).Count -eq 0){Write-Host "ALREADY R79: $n" -ForegroundColor Green; continue}; if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){Write-Host "SKIP RUNNING: $n" -ForegroundColor Yellow; continue}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(Test-Path -LiteralPath $q){$v=Join-Path "$b\$n" $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force}}; if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){Write-Host "SKIP RUNNING: $n" -ForegroundColor Yellow; continue}; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; New-Item -ItemType Directory -Path (Split-Path $q) -Force | Out-Null; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw "Hash mismatch: $q"}}; Write-Host "R79 UPDATE SUCCESS: $n" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path "$b\$n" $f.Relative; if(Test-Path -LiteralPath $v){Copy-Item -LiteralPath $v -Destination $q -Force}elseif(Test-Path -LiteralPath $q){Remove-Item -LiteralPath $q -Force}}; throw}}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## 通常配布時の配信停止最小化方針（2026/12/09）
ユーザー決定：NIMOは配信停止後に視聴者側の再生ボタン再操作が必要となり視聴者減少につながるため、通常更新での本番→予備配信→本番復帰（各枠2回停止）は採用しない。ユーザーが本番配信を停止し対象OBSを正常終了した後、既存成功済み一括更新コマンドで停止済み全対象を更新・SHA照合し、本番OBSを正しいCLaunch本番登録から起動して配信再開する（各枠停止1回を目標）。起動前後の実パス照合・二重起動防止を維持。配信録画中・起動中・確認不能対象は更新禁止。残りR79対象はNew/Mix2/Conan、現配布5/8。予備は検証・障害代替用に維持。配信分離・RTMP中継等の追加開発は採用しない。停止・再開はユーザー操作、無断実行なし。

## R79残り3本の配布事前準備成功（2026/12/09）
E:\Downloads\R79_Final_Ready に既存R79 ZIPを外側/内側ハッシュ照合して展開済み、同梱DLL2箇所を既知R79 DLL SHA256と照合済み。初回サービスJSON解析は文字コード問題で失敗、UTF-8明示・例外内容非表示で再確認成功。配信設定の内容・認証情報は記録しない。precheck.jsonに3本のTarget/ProfileDir/ServiceFile/ServiceHashをPC内保存。New=異世界新作、Mix2=異世界色々２、Conan=コナン２の本番実プロファイル一致・キー非空確認済み。正しい配信先への認証を独立に保証するものではない。Mix2二重起動は準備時点で残存。対象本番3本をユーザーが正常終了した後、展開済みパッケージを利用して更新・配信設定ハッシュ照合・本番実行パス指定起動を行う。配信開始はユーザー操作。配布5/8から変動なし。準備コマンド実行時の認証情報を含むエラー出力は転記禁止。

## 旧OBS配信2枠の移行事前照合成功（2026/12/09）
通常インストールOBS 32.2.2の実ウィンドウは異世界ロング（確認時PID1668）、異世界色々１（同9280）、両方シーン=アニメ、起動時profile引数なし。移行先C:\OBS_Isekai_LongおよびC:\OBS_Isekai_Mix1の保存済みプロファイルはそれぞれ異世界ロング、異世界色々１、SceneCollection=アニメ、R79 DLL SHA照合True。旧通常版の対応プロファイルとのTypeMatch/ServiceMatch/ServerMatch/StreamKeyMatchは両枠とも全True。他の旧プロファイルとはキー不一致。認証情報自体は保存しない。シーン内部ソース、再生リスト内容、実配信再開は未確認。旧OBSのDLLは変更しない。旧2枠は移行先R79適用済みなので各枠1回の停止で順次切り替え可能。残りNew/Mix2/Conanは準備済み一括更新後に個別起動する。全5枠の同時停止不要。PIDは確認時点の値であり起動/終了前に再照合する。配布率5/8から変動なし。


## R80配信状態表示の可変幅候補（2026/12/09）
ユーザー承認によりR79製品SHA 428813ae44baae15c6d7cfa650654f7c0e3b1557から直接分岐。PlaylistDock.cpp の最大状態文字幅固定を現在文字幅+2へ変更、状態と透過スライダー間を8論理px固定。既存profile stretch、スライダー56×18、閉じる22×22、タイトル高さ24、その他全ソース維持。製品SHA 05184927bfb50742684fceb715b963603c7cc773、branch r80-stream-status-width、workflow SHA 603a5592780c569d26c9e6eaef4f1b21367eb8b2、.github/workflows/r80-windows.yml。逆差分完全一致、製品差分1ファイル2追加4削除、R79成功workflowの版名と固定SHA以外一致確認。未ビルド・未実機。手動ビルド後、停止済み予備OBSのみで状態表示幅、文字切れ、総幅、スライダーと閉じる位置、テーマ・既存余白を限定確認。最小幅付近の実挙動未確認。R79正本維持、配布5/8（最新DLL再照合なし）。ロング本番への移行成功をユーザー報告。Mix1停止状態でhw_decode=true、monitoring_type=0、looping=true保存確認、起動未確認。新作・ロングのループ設定漏れにより新作映像一時停止・視聴者減少のユーザー報告あり。今後移行前にメディア側・Deck側ループを区別して確認。稼働中の設定ファイル直接変更禁止。Mix2二重起動は未解消。R80を本番へ未適用。


## R80ビルド成功（2026/12/09）
mainに手動workflowのみ登録したコミット 1e1dde185293abd5116a95eda1f42df033f70d69、製品SHA 05184927bfb50742684fceb715b963603c7cc773。Run 48246312827、全既存試験・再生回帰・編集ガード・Windowsビルド・パッケージ照合成功。Artifact 16257435144、PlaylistDeck-R80-Windows.zip、788948 bytes、GitHub公開外側digest EA0395CFFA56041EADB823680FD5EDE0A9ECEB9939384B85B8FF5881761AE810、期限2026-12-16 06:48:28 UTC。予備OBS限定更新、起動中は保留。実機レイアウト・DLL配置未確認。R79正式正本維持。


## R80予備OBS更新成功（2026/12/09）
ユーザーが共通予備OBSへのR80更新成功を報告。実行ログ・DLL SHA256の具体値は未提示。配信中表示の実機確認は未実施。確認のためだけの本番配信停止・試験配信は行わず、停止中のレイアウト確認と次回通常配信時の状態表示確認に分ける。R80は候補のまま、R79正式正本を維持。追加開発不要。


## R80正式正本確定・色々1移行成功（2026/12/09）
ユーザーが予備OBSの停止中表示画像、Mix1の配信中表示画像と成功報告を提示。配信状態右寄せ・可変幅の今回指定修正を承認済みとしR80製品SHA 05184927bfb50742684fceb715b963603c7cc773を正式正本とする。全幅・最小幅・全テーマの個別実測、長時間安定性は未確認。R80 DLL SHA256 F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF、Mix1とUpdateBackupで実機ハッシュ一致。R80配布2/8=25%。ロングはR79で移行成功、色々1はR80で移行成功。Mix1はループTrue、HWデコードTrue、音量1、Muted False、LevelAnchorありを保存値確認、Monitoring 2に戻っていたためUIで無効化後ユーザー再生問題なしと報告。旧OBS終了有無は未確認。残り6本へのR80配布は停止済みのみ、配信中の環境を中断しない。次は停止済みMainBackup/PlaylistDeck等の適用、残り本番はユーザー指定順に停止・更新・動画位置合わせ・配信再開。Mix2二重起動解消要。R79復元資産維持。


## R80正式配布4/8（2026/12/09）
ユーザーの一括更新実行結果：DLL SHA256 F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF。OBS_MainBackup、OBS_PlaylistDeck UPDATE SUCCESS、OBS_Isekai_Mix1、OBS_UpdateBackup ALREADY R80。OBS_Isekai_New、OBS_Isekai_Long、OBS_Isekai_Mix2、OBS_Conan SKIP RUNNING。配置・ハッシュ照合済み4/8=50%、前回比+25ポイント。今回更新2本は起動未確認。残り4本は配信録画終了・対象exe停止後に同じR80一括更新コマンドを再利用。配信中断は最小化し、Mix2の二重起動は実行パスと配信録画状態を識別してから解消。移行時は同一動画・再生位置・メディア側とDeck側のループ・音声を確認して配信切替。R79復元資産維持。追加開発なし。


## R80色々2更新・配信再開成功（2026/12/09）
ユーザー報告によりMix2のR80差し替え・配信再開成功。配布5/8=62.5%、残りConan/New/Long。直前の実機照会でMix2二重起動解消済み（1プロセス）。共通予備OBSを同一動画・再生位置の参照用に起動し、予備からは配信せず本番更新後に再同期する方式を採用。NIMOは今回、配信停止から間隔を空けた再開で視聴側自動再接続成功とのユーザー報告。必要間隔・再現性未確定。更新コマンドは配信停止前に提示し返答待ちによる停止延長を避ける。本番起動は照合済みCLaunch登録を優先。次はConan、以降New/Long。Mix2更新時の実行ログ・個別ループ保存値の再提示は未取得。予備OBS終了有無未確認。


## R80コナン更新成功・NIMO再接続運用（2026/12/09）
初回Conan更新はCONAN OBS RUNNINGで書き込み前中止。旧DLL SHA256 5340FE6034C011649FCDA761D2614B83A37604A83522EDDCFE0C1E4BF0805AF9確認。原因は未確定、当時PID21772のまま。配信中事前検証で外側ZIP一致、対象exe/DLL存在、メディア1件、ループ未設定、対象1プロセス・パス不明0。E:\Downloads\R80_Conan_Ready_20261209_164228321 に展開、内側ZIP・同梱DLL2箇所のR80 SHA照合、ループ変更のメモリ上模擬試験成功。展開済み資産使用・最大15秒の正常終了待機・阻害PID表示・終了後最新シーン読込・バックアップ/照合/復元付き更新を実施し、ユーザーが更新と配信再開成功を報告。実更新ログの再提示なし。R80配布6/8=75%、残りNew/Long。NIMOはMix2に続きConanでも自動復帰成功。ユーザー観測では配信停止後プレイヤーが再生ボタン表示から再接続動作を始めた後にOBS配信開始すると自動再生、動作前に再開すると再生ボタン表示のままになる。内部仕様・必要秒数は未確定。今後は配信中に事前検証と展開を済ませ、予備OBSを非配信の再生位置参照に使い、本番停止1回、終了確認後更新、CLaunch本番起動・動画位置/ループ/音声確認、NIMO再接続動作を目視して配信再開。コマンドは停止前に提示。強制終了・配信中書換禁止。次はNewまたはLongのユーザー指定順。追加開発・再ビルド不要。


## R80新作更新成功（2026/12/09）
ユーザーが新作の本番更新手順後に成功を報告。R80配布7/8=87.5%（ユーザー報告ベース）、残りLongのみ。事前確認ではNew旧DLL E816706A81CBD9206AFDD9635585065E8546D9D1E551B8EA6450D00C98A8AC22、Long R79 DLL D6AD2ADFB1F3ECA8760B6DA7A7CBB4C537135195C8782E11ED0670CA3E7CD0E5。両方HWデコードTrue、Monitoring 0、LevelAnchorあり。Newループ未設定・EQ有効、LongループFalse。New初回更新はPID23640が起動中のため書込前中止（事前準備と本番更新の説明混同あり）。本番停止後、展開済みR80資産を使用する更新・ループON・EQ OFFのコマンド再掲後に成功報告。詳細ログ・更新後個別設定実測は未提示。次はLongのみ。事前照合済み資産 E:\Downloads\R80_Conan_Ready_20261209_164228321 を再利用し、ループON以外の設定を変更しない。予備Longを非配信の再生位置参照に使用。事前準備と本番更新を明確に区別し、本番停止前に実行コマンド全文を提示。NIMO再接続動作確認後に配信再開。R80全8本適用後は最終ハッシュ照合、通常運用へ移行。追加開発不要。


## R81 Ctrl+F修正候補（2026/12/09）
予備Longで虫眼鏡ボタンは正常、リスト内Ctrl+Fが開かないとユーザー報告。R80実ソースにrootのWidgetWithChildrenShortcutによるFind登録あり、既存リスト限定eventFilterはCopy/Pasteのみ。競合の実機確証は未取得。R81はR80正式正本から分岐、既存リスト限定ShortcutOverride/KeyPress経路にFindを追加し、既存検索ボタンclickを呼ぶ。自動反復除外、コピー/貼付・検索欄の通常入力・既存Find登録・検索UI・レイアウト維持。製品SHA 31ba3aa0515b2e8a57a55f775ec50237e25df989、branch r81-search-shortcut、main手動workflow登録SHA 2fc1b8e62269dc752a55e0e03742036f918d7ff6、.github/workflows/r81-windows.yml。逆差分完全一致、製品差分1ファイル9追加3削除、workflow再取得一致。未ビルド・未実機。次は手動ビルド、予備のみ更新、リストCtrl+F/虫眼鏡/検索文字入力・Escape・コピー貼付限定確認。Long本番R80更新保留、R80配布7/8ユーザー報告ベース。重要訂正：標準メディアソースのループはDeck連続再生に対してOFF、Deck側ループ使用。先の本番ループON指示は誤り、Mix1/Mix2/Conan/Newの保存値と連続再生要確認。実ソースMediaSourceController.cppはFFmpegのclear_on_media_end=false設定とmedia_ended通知接続を確認。配信停止・設定の無断修正なし。予備Longはメディアソース未設定だったためユーザーが設定中。今回の製品修正はCtrl+Fのみ。


## 予備Long Ctrl+F復旧確認（2026/12/09）
R63/R79/R80のFind登録とリスト限定キー処理は一致。他のOBSではCtrl+F正常とのユーザー報告。予備とMix1の配置DLLはR80同一SHA F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF、HotkeyFocusType一致、調査対象INI内OBS_KEY_F検出なし。稼働時ロードDLL未確認。予備リスト内ファイル名クリック後Ctrl+Fで検索欄表示成功とのユーザー報告。フォーカス要因が有力だが根本原因確定ではない。R81は不要として適用保留・修正終了、手動ビルド実行報告あり結果未確認。R80正本維持。次は予備Longの再生準備、本番Long更新はユーザー指示に従う。


## R80全8本体配布完了報告（2026/12/09）
予備Long準備後、本番Long停止・R80更新・起動・配信再開手順に対しユーザーが完了を報告。R80配布8/8=100%（ユーザー報告ベース）、全8本体の最終DLLハッシュ一括照合は未実施。LongはDLL・localeのみ更新するコマンドを提示、メディア設定変更なし、R81不適用。R80正式正本維持。次は読み取り専用の全8本体DLL SHA256照合と、誤ったループON案内を受けた環境のメディア設定確認（稼働中設定変更・停止禁止）。正常運用へ移行し、具体的不具合の指定がない限り追加開発不要。Long成功報告時の更新コマンド:
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3700X'){throw 'Wrong PC'}; $r='C:\OBS_Isekai_Long'; $p='E:\Downloads\R80_Conan_Ready_20261209_164228321\inner\obs-playlist-deck'; $dh='F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF'; function CheckStopped{$limit=(Get-Date).AddSeconds(15); do{$blocked=@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}); if(!$blocked.Count){return}; if((Get-Date) -ge $limit){$blocked | Select-Object ProcessId,ExecutablePath | Format-Table -AutoSize | Out-Host; throw 'LONG OBS RUNNING OR PATH UNKNOWN'}; Start-Sleep -Seconds 1}while($true)}; CheckStopped; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $b='E:\Downloads\BeforeR80_Long_'+(Get-Date -Format yyyyMMdd_HHmmssfff); $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative='obs-plugins\64bit\obs-playlist-deck.dll'})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); foreach($f in $files){$q=Join-Path $r $f.Relative; if(Test-Path -LiteralPath $q){$v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; New-Item -ItemType Directory -Path (Split-Path $q) -Force | Out-Null; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host 'LONG R80 UPDATE SUCCESS' -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; if(Test-Path -LiteralPath $v){Copy-Item -LiteralPath $v -Destination $q -Force}elseif(Test-Path -LiteralPath $q){Remove-Item -LiteralPath $q -Force}}; throw}
```


## R80最終配布照合完了（2026/12/09）
ユーザー実機PowerShell出力で OBS_Isekai_New、OBS_Isekai_Long、OBS_Isekai_Mix1、OBS_Isekai_Mix2、OBS_Conan、OBS_UpdateBackup、OBS_MainBackup、OBS_PlaylistDeck の8本体すべて R80 PASS。配置DLL SHA256 F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF に全件一致。配布率8/8=100%、最終配置照合率8/8=100%。正式R80正本維持、R81不適用。実機全機能・長時間安定性の一律PASSではない。以前のメディアソースlooping設定案内の誤りに関する実設定・連続再生確認は未完了、配信中の変更や停止を要求せず通常運用で確認。新規ビルド不要、追加開発終了、通常保守運用へ移行。


## メディアソースループ設定是正（2026/12/09）
新作で同一動画が2回再生されたとユーザー報告。OBS標準メディアソースのloopingがONだったことを実機でユーザー確認、OFFへ変更。その後全配信枠のチェックを外したとの報告。R80実ソースではFFmpegのlooping強制OFF処理なし、media_endedでDeckが次動画へ進む構成。OBS側ループONの誤案内を撤回し、OBS側OFF、Deck側リストループON、1曲リピートOFFを運用仕様とする。設定是正はユーザー報告済み、次動画への自然切替は未確認。R80全8本体配布・ハッシュ照合100%維持。DLL変更・再ビルド・再起動不要。通常運用で確認。


## メインPC R80配布（2026/12/09）
ユーザー指定でRYZEN3900にも導入。D:\Downloads\PlaylistDeck-R80-Windows.zip 788948 bytes、正式外側SHA EA0395CFFA56041EADB823680FD5EDE0A9ECEB9939384B85B8FF5881761AE810。OBS 33.0.3の C:\OBS_SubBackup、OBS_Sub_Conan、OBS_Sub_Isekai_Long、OBS_Sub_Isekai_Mix1、OBS_Sub_Isekai_Mix2、OBS_Sub_Isekai_New の6本体で一括更新結果R80 PASSをユーザー提示。外側・内部ZIP、同梱DLL2箇所、配置DLL・locale照合付き更新コマンドによる成功報告。配置DLL SHA F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF。バックアップ D:\DevWork\Archive\BeforeR80_Main_<timestamp>、展開 D:\DevWork\Temp\PLD_R80_Main_<timestamp>（実timestamp未取得）。6本体の起動・個別動作は未確認。残り C:\OBS_vaughn（33.0.3、既存Deckなし、新作とGGテストの2配信プロセス共用）を後日導入するユーザー指示あり。メイン固定対象7本体、6/7=85.7%。サブ8/8維持。Vaughnの両プロセス停止後のみ新規導入、プロファイル・シーン・リスト構成を事前確認。通常版32.0.4、OBS_UpdateBackup（メインPC、Deckなし）、OBS_vaughn 2（32.0.4）は今回対象外。配信中プロセス・設定には触れない。


## メインPC CLaunch実登録構成（2026/12/09）
RYZEN3900、ユーザー提示の実機PowerShell出力と画像に基づく。CLaunch実行パス C:\Program Files\CLaunch\CLaunch.exe。調査対象INIは C:\Program Files\CLaunch\Data\3900 RYZEN\CLaunch.ini と同Data\april\CLaunch.ini。出力上、OBS関連登録は後者の見出し以降に表示されたが、現在実際に使用中のINIは別途確認されていない。サブ代替 Page002: Btn001 Position33 異・新作=C:\OBS_Sub_Isekai_New、Btn002 Position34 異・ロング=C:\OBS_Sub_Isekai_Long、Btn003 Position35 異・色々1=C:\OBS_Sub_Isekai_Mix1、Btn004 Position36 異・色々2=C:\OBS_Sub_Isekai_Mix2、Btn000 Position37 コナン=C:\OBS_Sub_Conan。OBS予備 Page003 Btn000 Position27 OBS更新用=C:\OBS_UpdateBackup。上記6ボタン共通：File=<各本体>\bin\64bit\obs64.exe、Directory=<各本体>\bin\64bit、Parameter=--portable --multi --disable-updater。その他 Btn031 Position53 Vaughn用=C:\OBS_vaughn\bin\64bit\obs64.exe、Directory=C:\OBS_vaughn\bin\64bit、Parameter空欄、ページ番号未取得。Vaughn用の2配信プロセスは現在値として流用しない。重要：OBS更新用はOBS_SubBackupではなくOBS_UpdateBackupを起動する。SubBackupはR80配布照合済みだが今回の関連登録出力に該当ボタンなし。UpdateBackupは先の実機調査でOBS33.0.3、Deckなし。追加導入の指示未取得につき既定のメイン配布対象7本体・6/7=85.7%を維持し、UpdateBackupは未導入の別本体として記録。各起動プロファイル・シーン・リスト内容は今回未確認。サブPCのCLaunch構成と区別し、起動案内時は本体実パス・稼働有無を確認。調査による設定変更・起動・停止なし。


## メインPC独立配信テスト環境完成（2026/12/09）
ユーザー承認でRYZEN3900に C:\OBS_Test を新設。GGは正式採用未定の候補であり、汎用配信テスト環境として使用。元のC:\OBS_vaughnと%APPDATA%\obs-studioは維持。本番新作を停止せずGGのみ終了。停止済みOBS_SubBackupからbin/data/obs-pluginsをコピーし、元APPDATAのGGプロファイルとアニメ配信.jsonを独立config\obs-studioへコピー、basic.ini/service.json/sceneのSHA一致およびR80 DLL SHA F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF確認成功。初回起動でobs-x264未ロード警告、原因はOBS33.0.3のcoreフォルダコピー漏れ。D:\Downloads\OBS-Studio-33.0.3-Windows-x64.zipからcore全体のみ限定展開（件数10000以下、1GB以下、パス検査、サイズ照合、停止確認）、OBS_TEST CORE RESTORE SUCCESS、R80ハッシュ再照合成功。再起動後ポータブルモード、GG、アニメ配信、映像と音声メーター、Playlist Deck表示確認。旧Media Playlist Sourceは赤文字・非表示、削除せず維持。標準メディアのloop OFF、hw decode ON、clear on end OFF確認。起動後service.jsonの移行元とのSHA一致 GG STREAM SETTINGS MATCH。CLaunch OBS予備タブに配信テスト登録、File=C:\OBS_Test\bin\64bit\obs64.exe、Directory=C:\OBS_Test\bin\64bit、Parameter=--portable --multi --disable-updater、既起動時アクティブ化を案内しユーザー実施報告。Position未取得。配信テスト開始案内後ユーザー『できた』報告、個別接続ログ・長時間安定性未取得。構築完了扱い。新規環境は既存固定配布母数（メイン7、サブ8）と別管理。既存対象は14/15、残りメインOBS_vaughn。OBS_UpdateBackup未導入は別途指示待ち。今後OBS33系の複製ではcoreを欠落させない。認証情報の外部登録なし。


## 両PCの通常配信役割・名称訂正（2026/12/09）
ユーザー明示：メインRYZEN3900の通常本番配信は「新作」のみ（C:\OBS_vaughn、R80未導入）。「新作」とサブの「異・新作（異世界新作）」は別枠。従前のメイン本番を異世界新作とした記載は誤りであり本節で訂正する。サブRYZEN3700Xが異・新作、異・ロング、異・色々1、異・色々2、コナンの通常本番5枠を担当。メインのOBS_Sub系はサブ代替用。OBS_TestはGG等の汎用試験配信用で通常本番枠に含めない。ユーザーはGGテスト配信中と明示。通常運用の担当構成はメイン1枠＋サブ5枠で、実際の同時稼働数はその時点で確認する。残るR80導入対象はメインの新作用OBS_vaughn、配信停止可能時に実施。既存設定変更なし。


## メイン本番OBS命名・移行方針確定（2026/12/09）
ユーザー承認：旧C:\OBS_vaughnの移行先はC:\OBS_Main、プロファイル名「新作」、CLaunch登録名「新作」、OBS33.0.3、Playlist Deck R80、独立ポータブル設定。配信サイト名に依存しない用途別命名を採用。NIMO/Vaughn等の配信先が変わっても本体名を維持する。旧OBS_vaughnとAppData設定は移行成功まで保護。新作配信中に読み取り調査と独立環境の準備を行い、最終切替時のみ停止。GG試験配信OBS_Testには触れない。新作の実プロファイル・シーン・同時配信設定・再生方式は移行前に確認し、現行正常設定を維持する。OBS33系複製時はcoreを含める。現時点では命名決定のみ、新環境作成・設定変更・配信停止は未実施。既存メイン配布対象のOBS_vaughn枠を移行先OBS_Mainに引き継ぐ方針で、旧本体を二重に配布母数へ算入しない。


## R82追加改善候補・残作業（2026/12/09）
ユーザー指定4件を順次実装：①外部ファイルをリスト外の操作パネル・ツールバーへドロップすると末尾追加、リスト内は既存挿入維持。②PotPlayer風の内部ドラッグ中の行自体の移動表示、単一・複数選択、相対順、周囲行の詰め、自動スクロール、ドロップ確定・キャンセル復元、再生位置・Undo維持。③追加＆編集内でファイル名から戻す／ファイルの保存場所を開く／ファイルパスをコピーの3項目をフォルダーを追加の直下へ一括移動、残り順序維持。④ライトテーマ通常文字濃色化、暫定ファイル名#202020～#2A2A2A、番号#4A4A4A、時間#3A3A3A、件数合計#444444、既存青文字・緑表示・レイアウト・透過・6テーマを維持、背景変更は別判断。R82はR80正本から分岐し①のみ実装。branch r82-drop-append、product 9c566e8eaaaeb89f1e43cd06021e0c5282c38106、manual workflow .github/workflows/r82-windows.yml main commit 38e1cc73e6a726c5ddc3144cca182d6295eb4979。PlaylistDock.cppのみ、既存onFilesDropped(paths,playlist_.size())へ接続、root/cardと既存drop受付子widgetを対象、list subtree除外、外部ローカルメディアCopyAction限定。再取得完全一致・逆差分一致。Windowsビルド・実機未確認、子widget経由のイベント伝播も実機確認対象。R81不採用。4件完成0/4。次は手動ビルド→停止済み予備に限定適用→リスト外末尾追加、リスト内挿入、複数、重複、再生位置確認。配信中本番・GG変更禁止。
OBS_Main移行状況の追記：ユーザー実機で本体構築・R80配置成功、ProgramData obs-multi-rtmpを独立config pluginsへコピー、NIMO basic.ini/service.json/obs-multi-rtmp.json一致。CLaunch OBS本番タブ新作登録済み、--portable --multi --disable-updater --profile "NIMO" --collection "リアタイ"、アクティブ化。旧本番NIMO/リアタイ、通常ウィンドウキャプチャ、標準メディア未登録、Advanced Scene Switcher 1.32.6。リアタイ.json一致、マクロはscene_switch中心、一部streaming等、PotPlayer直接操作は提示action一覧になし。新作アニメ.dplから D:\Downloads\新作アニメ.m3u8 59件・重複14件、存在と順序照合成功。OBS_Main未起動、本番移行保留。最終切替前の最新設定再同期、マクロ二重実行防止、通常シーンのみメディア追加、再生リスト移行、NIMOプロファイルを新作へ改名とCLaunch引数更新が残る。既存本番とGG維持。


## R82 Windowsビルド成功（2026/12/09）
Run 48321351509、job 148364434396 success、既存試験・再生回帰・編集ガード・Windowsビルド・パッケージ内部DLL一致・Artifact生成成功。Artifact 16293574247、PlaylistDeck-R82-Windows.zip、792292 bytes、外側SHA256 1B9E2225E5ABB3E11C0D0F2AAF5F511D0469410B3A8A49D6D15D5F2557A7F78E、期限2026-12-16T14:16:50Z。内側ZIPと同梱DLLの実測は更新時に実施。R80正式正本維持。メインRYZEN3900の停止済みC:\OBS_SubBackupのみ候補適用予定。実機未確認、配信中環境・OBS_Main変更なし。


## R82限定実機確認（2026/12/09）
メインRYZEN3900 C:\OBS_SubBackupへ候補更新をユーザー実施報告。更新出力・R82固有DLLハッシュ未取得。管理者PowerShellから起動時はリスト内外ともドラッグ禁止。対象予備を終了し通常権限ショートカット（リンク先 "C:\OBS_SubBackup\bin\64bit\obs64.exe" --portable --multi --disable-updater、作業フォルダー C:\OBS_SubBackup\bin\64bit）から起動後、ユーザー『リスト外ドロップ最下部に追加された』報告。外部ドロップ末尾追加の実機成功、権限差が原因の可能性高いが権限実測なし。複数追加・既存リスト内挿入・重複・再生位置維持とDLL固有ハッシュは未確認。PotPlayer風行移動表示は②として未実装。既存内部並び替え自体の可否は未確認。R80正式正本を維持し残り①の限定確認後にR82確定、②へ進む。本番・GG・OBS_Main変更なし。


## R82操作確認成功（2026/12/09）
ユーザーが通常権限で起動したメインPC C:\OBS_SubBackup にて、リスト外への複数ファイル末尾追加、リスト途中への外部ファイル挿入、リスト外ドロップ時の重複拒否について『全部OK』と報告。①の指定操作は成功。再生中に試したかは明示されていないため再生位置維持の個別実測は未取得。R82固有配置DLL SHA256の出力も未取得。R82を操作確認成功候補とし、R80の正式配布正本と復元資産を保護する。追加改善の実機操作成功数1/4。次の指定対象②PotPlayer方式の内部ドラッグ移動表示（単一・複数選択）。R82コミット9c566e8eaaaeb89f1e43cd06021e0c5282c38106を次候補の基礎とする。配信中環境・OBS_Mainは変更しない。


## R83内部ドラッグ行移動表示候補（2026/12/09）
R82操作成功候補9c566e8eaaaeb89f1e43cd06021e0c5282c38106を基礎に②のみ修正。branch r83-drag-row-preview、product 03b840df6dc0c3805d7106a4bb209869da653b57、main workflow commit d4a63acba5481c0d278bdd9cf396395b0bb09859、.github/workflows/r83-windows.yml。PlaylistView.cppのみ修正、既存内部ドラッグのpaintEventで選択行・残り行を既存destination計算と同じ順に描画、実モデルはドロップまで不変、既存delegate使用、外部ドロップ青線・自動スクロール・Esc・確定処理を維持。行境界単位の表示移動であり連続ピクセル追従は未実装。20000行超では既存マーカーへフォールバックする保守的な上限を設定（ユーザー未指定の実装判断）。再取得ソース完全一致、変更範囲の静的照合済み。Windowsビルド・透明背景の再描画・表示と確定位置一致・複数選択・Esc・スクロール・再生位置維持は未確認。ユーザー手動ビルド待ち。実機操作成功数1/4、②候補作成・静的照合まで。R80正式配布正本、R82成功候補と本番環境を保護。


## R83 Windowsビルド成功（2026/12/09 JST）
Run 48329088236、job 148392263883 success。既存テスト・再生回帰・編集ガード・Windowsビルド・内部パッケージハッシュ検証・Artifact生成成功。Artifact 16297648239、PlaylistDeck-R83-Windows.zip、800070 bytes、外側SHA256 A9FC0DF81C7E45578679A6470F13B08CD4EB8A192CACB6D9354DA5AFD5B11BC7、期限2026-12-16T14:54:32Z。メインRYZEN3900の停止済みC:\OBS_SubBackupのみ更新案内、D:\Downloads、外側・内側ZIP照合、DLL同梱一致、バックアップ、配置照合付き。実機更新結果・DLL固有ハッシュ・ドラッグ表示未確認。通常権限ショートカットを使うこと。外部ドロップ青線方式はユーザー承認済み、維持。R82成功候補、R80正式配布版、本番・GG・OBS_Main保護。追加改善実機操作成功1/4。


## R83実機操作成功報告
ユーザーはR83更新・通常権限起動・単一行移動・複数行移動・周囲行の詰め表示の確認案内に対して「OK」と報告。②の操作確認成功として扱う。配置DLL固有SHA256、Esc、自動スクロール、Undo/Redo、再生位置、透過背景ごとの個別確認結果は未取得。R83を次候補の基礎とする（product 03b840df6dc0c3805d7106a4bb209869da653b57）。R80正式配布正本・R82成功候補を保護。追加改善の操作成功2/4、次対象③追加＆編集メニュー順序変更。外部ファイル追加は既存青線方式維持をユーザー承認済み。本番・GG・OBS_Main変更なし。


## R84メニュー順序変更候補（2026/12/10）
R83操作成功候補03b840df6dc0c3805d7106a4bb209869da653b57を基礎に③のみ修正。branch r84-edit-menu-order、product fa4a8eda620944fce9cd54308b2ff62e01b1a874、main workflow a60dbd7e98cd670c9380d4d113722f324aa9b30d、.github/workflows/r84-windows.yml。PlaylistDock.cppの追加＆編集メニュー内でResetName/OpenFileLocation/CopyFilePathをAddFolder直下に移動。既存コールバック、選択条件、その他順序を維持。逆差分一致・再取得一致・メニュー順序静的照合済み。ビルド・実機未確認。手動ビルド待ち。追加改善操作成功2/4。残り④ライトテーマ文字コントラスト。ユーザーは全対象への適用希望、4件完成後にまとめて配布する方針を案内。固定対象サブ8＋メイン7、OBS_Test別管理1、計16候補、配信中環境は停止可能時のみ更新。OBS_Main移行は未完了。


## R84ビルド・メニュー表示確認成功（2026/12/10）
Run 48332123334、job 148403184081 success、既存テスト・Windowsビルド・パッケージ検証成功。Artifact 16298317969、PlaylistDeck-R84-Windows.zip、800362 bytes、外側SHA256 78DFD9CD7ACCFF6E45FE5E0E2637BD043974313474818E4AB645754B32E22E93、期限2026-12-16T15:09:21Z。メインC:\OBS_SubBackup更新案内後、ユーザー提示画像で追加＆編集メニューの全9項目が指定順に表示されることを確認。③表示成功。個別コールバック動作、配置DLL固有SHA未取得。R84 product fa4a8eda620944fce9cd54308b2ff62e01b1a874を次候補基礎とする。追加改善操作・表示成功3/4。残り④ライトテーマ文字色。正式配布R80保護、全対象配布は4件完成後。画像のファイル欠落表示は予備環境の別件であり今回変更対象外。


## R85ライト文字コントラスト候補（2026/12/10）
R84成功候補fa4a8eda620944fce9cd54308b2ff62e01b1a874を基礎に④のみ修正。branch r85-light-text-contrast、product eb26092db1cc6cbc325cef325b71b7c68aa5ada3、main workflow b9f0fad43fa3979c031d104f73cf7741c73edbeb、.github/workflows/r85-windows.yml。実ソースDeckStyle.hppのtextSecondaryはWindowTextにalpha160を適用、ItemDelegate通常文字も利用していた。PlaylistDock.cppのみ変更。既存isDark判定とBase明度で明るい通常行に限定、ファイル名#202020、番号#4A4A4A、時間#3A3A3A、明るいテーマの件数合計#444444、いずれもalpha255。選択・再生中・欠落警告・ダーク系・背景・透過・フォント・配置・他のsecondary利用箇所を維持。テーマ名称ではなく既存明度判定を用いるため明るい他スタイルも対象となり得る。逆差分一致・再取得一致。Windowsビルド・実機色・6スタイル個別未確認。手動ビルド待ち。操作成功3/4、④静的修正完了。全対象配布は実機成功後。R80正式版およびR82～R84成功候補・本番環境保護。


## R85 Windowsビルド成功（2026/12/10）
Run 48333842805、job 148409333053 success。既存テスト・再生回帰・編集ガード・Windowsビルド・パッケージ検証成功。Artifact 16300083850、PlaylistDeck-R85-Windows.zip、800920 bytes、外側SHA256 1ED0FAF33171FF789DBB4742B5D869D2E5964FF67FD10B8C682B16785953C78E、期限2026-12-16T15:17:20Z。メインRYZEN3900の停止済みC:\OBS_SubBackup限定更新を案内。実機配色・配置DLL固有SHA未確認。通常権限ショートカットで起動しLightの通常文字を確認、Darkの変更なしも確認予定。操作成功3/4、R85実機成功後に正式版確定・全対象配布へ進む。本番・GG・OBS_Main変更なし。


## R85実機未達・R86再修正候補（2026/12/10）
ユーザー提示PowerShell出力 R85 UPDATE SUCCESS、DLL SHA256 A6FBC85034D39A4C726EE661CAC328D675E34C505B8945330EEBCECFE2E31081、復元バックアップ D:\DevWork\Archive\BeforeR85_20261210_002403040。R84 DLL F209B5C7ED155FE2676041866C0DD1BFE5E5AD46849397156EA49917254BE5EA。R85のLight実機画像で通常文字濃色化の目標未達。描画オプションのパレットとホストパレットの違いを原因候補としたが実機パレット未取得で断定不可。R86 branch r86-host-light-contrast、product 7453df79d40a5051ab274672ae0ff6ce68ddc64e、main workflow 7fb1bfaa07bdbd57843bc3919ea11e04521c4103、.github/workflows/r86-windows.yml。PlaylistDock.cppの通常行および件数合計の明暗判定のみ、R79成功済みfloatingTitleBackground(QApplication::palette())を利用する方式に変更。色指定、選択・再生中・欠落色、背景透過、フォント、既存機能維持。逆差分・再取得一致。ビルド・実機未確認。手動ビルド待ち。操作成功3/4、R85正式昇格なし、R84成功候補とR80正式配布版を保護。本番・GG・OBS_Main変更なし。


## R86 Windowsビルド成功（2026/12/10）
Run 48340271162、job 148432485270 success。既存テスト・再生回帰・編集ガード・Windowsビルド・パッケージ検証成功。Artifact 16303771588、PlaylistDeck-R86-Windows.zip、800755 bytes、外側SHA256 490791B017F8770169AC92A9F3D9CDF8A13803277760532F86A46EB29CA5D4AE、期限2026-12-16T15:48:12Z。メインRYZEN3900停止済みC:\OBS_SubBackup限定更新案内。実機配色・配置DLL固有SHA未確認。通常権限ショートカット起動でLight通常文字確認。成功3/4、④ビルド済み。R84成功候補とR80正式配布版を保護。本番・GG・OBS_Main変更なし。


## OBS_Main本番移行・R84配置成功（2026/12/10）
ユーザー承認により旧新作本番OBS_vaughnを通常終了し、停止確認付きコマンドでAPPDATAからNIMO basic.ini/service.json/obs-multi-rtmp.json/リアタイ.jsonをOBS_Main独立configへ同期、R84 DLL・locale配置と全対象ファイルハッシュ照合を実施。ユーザー出力 OBS_MAIN R84 PREPARATION SUCCESS 2回、DLL F209B5C7ED155FE2676041866C0DD1BFE5E5AD46849397156EA49917254BE5EA。バックアップ D:\DevWork\Archive\BeforeMainMigration_20261210_094247084（初回、復元優先）、同BeforeMainMigration_20261210_094248007（2回目）。旧環境・GG維持。OBS_Main未起動、標準メディア追加・リスト移行・プロファイル名変更・ランチャー引数変更未実施。旧配信アカウント規制・新アカウント未設定とのユーザー報告あり。配信設定の変更や規制回避は作業対象外とし、配信を開始しない状態でローカル再生移行のみ行う。次は自動配信開始マクロの安全確認、通常シーンのみ標準メディア追加、M3U8取り込み。本番開始は別判断。R86は予備実機未確認。


## OBS_Main起動確認・再生方式保留（2026/12/10）
OBS_Main準備後、シーンスイッチャーactive=True、日曜ニチアサ配信開始pause=True、配信終了pause=Falseを実機保存値で確認。移行作業中のみactive=Falseへ変更成功、バックアップ D:\DevWork\Archive\BeforeMainMacroPause_20261210_094419923.json。ユーザー起動画像でOBS33.0.3ポータブル、NIMOプロファイル、Deck表示、配信録画停止、シーンスイッチャー停止を確認。初回アニメ配信コレクションだったためUIでリアタイに切替、通常シーン映像表示と既存5シーン確認。ユーザーは当面メディアを使用しないと明示、通常シーンに標準メディアソース「メディア」を追加したが非表示、既存ウィンドウキャプチャ表示維持を画像確認。PotPlayer方式継続、Deckへの新作リスト移行は保留。次は実行パス照合、シーンスイッチャーの既存設定復帰、必要に応じプロファイル名とCLaunch引数整合。配信開始・アカウント設定は今回対象外。R84配置済み、R86未確認、旧環境・GG保護。


## OBS_Mainプロファイル・ランチャー・マクロ復帰（2026/12/10）
ユーザー提示画像でプロファイルNIMOから新作へ改名成功、他5プロファイル維持、リアタイコレクション・通常シーンのウィンドウキャプチャ表示と音声メーター確認。CLaunch新作のプロパティ画像でFile=C:\OBS_Main\bin\64bit\obs64.exe、Directory=C:\OBS_Main\bin\64bit、標準ユーザー、既起動時アクティブ化確認。ユーザーは引数を --portable --multi --disable-updater --profile "新作" --collection "リアタイ" に変更したと報告。配信設定変更もユーザー報告のみ、認証情報取得なし。高機能シーンスイッチャー1.32.6の実行中表示と既存曜日別マクロ一覧を画像確認。個別マクロの全状態・実時刻動作、変更後ランチャー再起動、実行中プロセスのパス・ロードDLL最終照合は未確認。旧OBS_vaughnを復元用保護、GG維持。PotPlayer方式継続、メディアソース非表示。ローカル移行の主要設定完了、配信可否はサービス規約・規制状況に従う。配信開始操作は実施せず。次は読み取り専用の実行パス・ロードDLL照合、R86予備確認は別件。


## OBS_Main最終実行パス・ロードDLL照合成功（2026/12/10）
ユーザー実機出力でC:\OBS_Main\bin\64bit\obs64.exe稼働、C:\OBS_Test\bin\64bit\obs64.exe維持、旧OBS_vaughnプロセスなしを確認。ロード済みC:\OBS_Main\obs-plugins\64bit\obs-playlist-deck.dll SHA256 F209B5C7ED155FE2676041866C0DD1BFE5E5AD46849397156EA49917254BE5EAはR84と一致。新作本番ローカル環境移行成功。PotPlayer＋ウィンドウキャプチャ継続、標準メディア非表示、Deck再生移行保留。シーンスイッチャー実行中、ステータスドックだけ非表示を案内。実際の非表示・CLaunch再起動・時刻マクロ動作・配信接続は未確認。旧環境復元用保持。R86の予備実機配色確認は別件。


## 追加改善⑤ 再生中ファイルの中央フォーカス仕様確定（2026/12/10）
ユーザー承認：再生中ファイルへのフォーカス時および次動画への切替時、表示中のリストの縦中央に対象行を寄せる。先頭付近は上端、末尾付近は下端で自然に制限し、余分な空白を作らない。現時点の表示高さを基準とし、手動スクロール・編集中に強制的に戻さない。再生中の青文字、既存選択・再生位置・保存データを維持する。実装未着手。R86ライト文字色の実機確認を先行し、⑤はその後に個別修正する。既存4件の進捗母数は変更せず、⑤は新規追加対象として別記する。新作本番OBS_Mainの配信接続成功とのユーザー報告あり、接続失敗の原因は未確定。


## R87選択文字改善候補・追加改善⑥⑦承認（2026/12/10）
ユーザー承認：④のライト通常文字に加え選択行白文字を#202020へ変更、背景・再生中青・欠落警告・ダーク系維持。R86は実機未確認でありR87はその候補を基礎に選択文字のみ追加修正。branch r87-light-selection-contrast、product 0b76e7b46ca4cbc5e6ffb301f8cc91cf00154cfb、main workflow 33c1511782b220d4dd60ba84618be0714eb9dcb5、.github/workflows/r87-windows.yml。PlaylistDock.cppの既存ホスト明暗判定を通常・選択文字で共有、逆差分一致・再取得一致。Windowsビルド・実機未確認。④の合格条件は通常文字濃色・選択文字濃色・再生中青とダーク系維持。R86の改善効果はまだ未確認。追加⑥はR77成功時の上段上下視覚余白を現行画像・実ソースと照合し、崩れが確認された場合のみ最小修正、横幅・55:45配分維持。⑦は浮動Deck外枠四隅の控えめな角丸（暫定6～8px）、全6テーマ・背景透過・リサイズ・スナップフィット維持、必要最小限の検証。ユーザーは順序を委任し実装承認。順序④→⑤中央フォーカス→⑥余白→⑦角丸。既存4件成功3/4、新規3件0/3、固定母数を混同しない。R84成功候補およびR80正式配布版を維持。本番配信中環境は変更せず、停止済み予備で個別確認後に全対象配布。


## 追加改善⑦角丸仕様の 修正（2026/12/10）
ユーザー指定：角丸を強調せず、基本は四角形で角だけわずかに丸くする。従前の暫定6～8pxを撤回し2～3論理px程度を初期案とする。吸着時の隙間を増やさないことを優先。既存ウィンドウ矩形・スナップ位置・リサイズ・背景のみ透過を維持し、余計な余白・影を追加しない。実機DPIと吸着時の見え方で最終半径を判断。⑦未実装、現在対象④R87は変更しない。


## 追加改善⑦～⑩デザイン仕様確定（2026/12/10）
ユーザー承認：⑦外枠はPotPlayer参考のほぼ直角、角丸0～3論理px程度、細く控えめなテーマ対応境界線、余計な影・余白・吸着隙間を増やさない。角丸自体は必須でなく質感優先。⑧タイトルバー高さを現状より4～6px程度増加する初期案、文字・配信状態・スライダー・閉じるボタンの縦中央配置、既存文字/アイコンサイズと横位置維持。⑨再生ボタン列の上下余白を少し縮小（各2～3px程度を初期案、下段との間隔も約2pxを目安）、押しやすさ・シークバーとの間隔維持。⑩リスト内再生中行は既存青色・サイズ・背景を維持しRegular400→Medium500程度、下部再生中表示はA案の約10%拡大・現行ウェイト維持、強調しすぎない。青色濃色化・背景強調追加は不採用。通常行のフォントサイズ・ウェイト維持、まずR87の通常・選択文字濃色化を確認。画像上の見え方は実測フォントウェイトではない。R77視覚余白、55:45配分、全6テーマ、吸着・リサイズ、背景のみ透過、再生動作維持。各寸法は暫定案で実描画に基づく限定調整。実装順④→⑤→⑥→⑦→⑧→⑨→⑩、各成功後次へ。従来4件成功3/4、新規⑤～⑩成功0/6。R87手動ビルド未開始を確認、既存候補を再利用し不要な再実装なし。


## R87 Windowsビルド成功（2026/12/10）
Run 48480334767、job 148926068391 success。既存テスト・再生回帰・編集ガード・Windowsビルド・パッケージ検証成功。Artifact 16370507478、PlaylistDeck-R87-Windows.zip、800875 bytes、外側SHA256 7EDCAFD6BBE04B5B00DBD4735BFE2145E3D58BB80155F2A53F92060D01032FD7、期限2026-12-17T05:35:42Z。メインRYZEN3900停止済みC:\OBS_SubBackup限定更新案内。通常権限ショートカット起動後、Light通常文字・選択文字の濃色化、既存青文字およびダーク系配色の維持を確認する。実機配色・配置DLL固有SHA未確認。従来4件成功3/4、新規6件0/6。R84成功候補およびR80正式配布版保護。本番変更なし。


## R87実機配色比較・R88中央フォーカス候補（2026/12/10）
ユーザー提示の左R87予備（コナン、停止）・右R84本番（新作、再生表示）の比較画像で通常ファイル名、行番号、再生時間、選択行黒文字改善を確認。compare_lower.pngの件数合計表示領域の画像輝度も左の方が低く濃色化を確認（平均RGB輝度80未満の画素左115・右5、画像内実測であり実際の指定色の測定ではない）。④通常・選択文字の表示成功、再生中青・ダークテーマ個別確認と配置DLL SHA未取得のため正式確定は保留。R87候補を次の基礎として使用。CLaunch OBS予備タブ左下の登録は実機画像でC:\OBS_SubBackup\bin\64bit\obs64.exe、--portable --multi --disable-updater、作業フォルダー同bin\64bit、標準ユーザーを確認。名前Deck検証・既起動時アクティブ化を案内したが変更後画像未取得。R88 branch r88-centered-playback-focus、product cec6d65fe622c86031d8e5a39dedf3038759a53c、main workflow c3ffc488a7ac1af78a34a6fa09bd748e4a36f914、.github/workflows/r88-windows.yml。PlaylistDock.cppのみ、既存applyPlaybackのStarted/Staged時のEnsureVisibleをPositionAtCenterへ変更、先頭末尾はQtスクロール範囲で制限。マウス押下中のリスト操作・スクロールバー操作・ポップアップ・検索欄フォーカス時は旧スクロール位置を復元、既存選択・再生処理・明示的な再生中項目選択の既存PositionAtCenterを維持。タイマー追加なし。逆差分・再取得一致。ビルド・実機未確認、手動ビルド待ち。既存4件正式確認3/4、⑤～⑩成功0/6。R88実機で④の残りと⑤を確認し、次⑥へ。R84成功候補・R80正式版・本番環境保護。


## R89統合レイアウト候補（2026/12/10）
ユーザーが残り修正の一括提供を明示指示。R88候補cec6d65fe622c86031d8e5a39dedf3038759a53cを基礎にR89統合候補を作成。branch r89-integrated-layout、product 7362791187c2d8bbd9b5a4a5290d12387925e73d、main workflow 5180e419740ef4f24d50ad0b3e5452ea84600077、.github/workflows/r89-windows.yml。PlaylistDock.cppのみ変更。④R87配色維持、⑤R88中央フォーカス統合、⑥R77正本0317d1f595556fb378494448f2d8e6784d398194と現行の上段margins/spacingを照合し一致（6,4,0,0、spacing0、親spacing3、浮動上端0）、画像上の上下差は未実測のため既存維持。⑦角丸必須でないとのユーザー承認を踏まえ矩形維持、タイトル上左右とcontent外側左右下に1論理pxの境界線、テーマ明暗色#b8b8b8/#55585c、外部余白・影・mask・snap座標変更なし。⑧タイトルバー24→26論理px、ユーザーが既に高さ改善を指摘したため当初+4～6を+2に縮小。⑨card上下margins4→2、spacing2→1、ボタン寸法・アイコンサイズ・シーク動作維持。⑩再生中行だけMedium、青色維持、下部再生中文字は設定済みリストptの110%・既存太字維持、設定画面フォント変更時も同期。逆差分完全一致、再取得一致。R88個別ビルド不要、R89手動ビルド待ち。上段の実描画余白、タイトル高さの適否、枠の連続性、吸着時の隙間、下部の見た目と文字見切れ、再生行Mediumの実フォント、中央フォーカス・手動操作、Light/Dark配色は実機未確認。従来4件正式確認3/4、新規6件0/6、R89は候補。R84成功候補・R80正式配布版・R87通常文字成功画像を保護。予備OBSのみ適用し配信中環境は変更しない。今回統合以外の新機能追加なし。


## R90測定反映統合ビルド成功（2026/12/10）
R89からタイトル高さ32論理px（R87比+8、125%DPIで実描画43pxを目標）、card margins 4,2,4,1、spacing0、下部再生中文字を元のフォントの110%へ変更（リスト設定サイズとの連動追加は撤回）。R77上段設定維持、R88中央フォーカス、R87配色、R89境界線と再生行Mediumを統合。branch r90-measured-layout、product 43189b1772f35d6fd8ef6f9471eabadfa3e48908、workflow main 1ccdb1a221faac2a6d7a0d4013a3b73695b99c2c。Run 48497182319 job 148982255216 成功、既存全試験・再生回帰・編集ガード・Windowsビルド・パッケージハッシュ照合成功。Artifact 16376369691、PlaylistDeck-R90-Windows.zip、802146 bytes、外側SHA256 F790FB6DADB8B409D00F74C540AF0AAF31E8F0E4A98C22C487769BD58716C8D5、期限2026-12-17T07:39:48Z。メインRYZEN3900のD:\Downloadsから停止済みC:\OBS_SubBackupのみ更新。DLLハッシュ・実機描画・機能未確認。R88/R89個別ビルド不要。正式R80・成功候補R84維持。次はR90の実機画像を同DPI条件で測定し、中央フォーカス・選択文字・再生中文字・透過・吸着・ダーク系維持を限定確認。


## R91上段余白限定候補（2026/12/10）
R90比較画像へのユーザー評価：タイトルバー高さ改善承認、通常・選択文字改善維持、上段余白は不合格、再生中表示の強調不足、外枠質感不足。下部余白は追加変更しない。ユーザー指示で個別修正方式に復帰。R91 product 1b67522a563b493615011a59fc2b81c458a92e14、branch r91-upper-optical-gap、workflow main 2d0f90a229d4d4ad40500f5d919449feae2a5923、.github/workflows/r91-windows.yml。R90から浮動root上端マージン0→5論理pxのみ変更、125%で約6.25画素増加を予測。再取得一致。画像測定の過去報告は境界の識別に不確実性があり、実機の上下余白を改めて確認する。R91手動ビルド待ち。次は予備OBSで上段のみ確認、成功後に下部再生中表示を修正。R90候補・R84成功候補・R80正式版保持。R90の配置DLLハッシュ未取得。


## R91ビルド成功（2026/12/10）
Run 48517992245、job 149053004213、product 1b67522a563b493615011a59fc2b81c458a92e14、workflow main 2d0f90a229d4d4ad40500f5d919449feae2a5923。全既存試験、再生回帰、編集ガード、Windowsビルド、パッケージハッシュ検証成功。Artifact 16391088286、PlaylistDeck-R91-Windows.zip、802359 bytes、外側SHA256 2F0F08D31D228119C7EFF69BA26C2A927C048DEAC2C06ECE13F63D1C4960EC35、期限2026-12-17T09:48:42Z。メインRYZEN3900 D:\Downloadsから停止済みC:\OBS_SubBackupのみ更新。DLLハッシュ・実機余白未確認。R90維持部分は変更なし。次は上段余白のみ実画像で確認、成功後に下部再生中文字の強調へ。


## レイアウト修正の必須検証原則・R91合格撤回（2026/12/10）
ユーザー明示指示：レイアウト測定の誤りは重大な開発上の問題であり、今後の修正に恒久的に適用する再発防止事項とする。R91はユーザーが下側余白過大と指摘したため合格撤回。成功版昇格禁止。以前の回答における実測と称した数値は実行証拠・測定基準が不足しており、確定実測値として再利用しない。
- R77成功時の実描画範囲基準を優先。ウィジェット外枠・レイアウト設定値・論理px・画像画素・視覚的余白を混同しない。
- 修正前に元画像を実際に読み込み、対象操作帯の上下境界と測定対象ごとの文字・アイコン・BOX輪郭の描画範囲を特定する。画像切れ等で境界が不明なら測定不能と明示。座標原点、測定範囲、画素抽出閾値と上下端を記録し、アンチエイリアス・薄い輪郭・影の影響を考慮する。測定実行なしに数値を捏造しない。
- 同一DPI・拡大率・テーマ等の比較条件を確認。外枠だけの均等を視覚的中央配置の成功としない。文字・各アイコン・BOXを個別に比較し、ユーザーの視覚評価との不一致は原因を確認するまで不合格扱い。測定不能を合格にしない。
- 現行コードとR77成功コードを照合し、対象だけの最小変更量を根拠から決める。予測値は予測と明記し、修正後の同条件画像を測定して確認する。既存成功箇所を維持。実機確認とユーザー承認前に正本確定・進捗加算しない。
- 補助プログラムや新規管理体系は不要。既存画像・実コード・必要最小限の画像画素解析を用いる。次作業はR91上段余白の再調査・限定修正のみ。タイトルバー高さの承認済み状態を保護し、他の対象へ進まない。


## R92上段光学余白候補（2026/12/10）
R91画像 image(20261210-095249).webp 626x62を実際にPIL/NumPyで読み込み測定。原点左上0。RGB中央値をX=100..107,150..238,286..293,400..418,470..519,565..574で算出。タイトル背景Y0..5（236→234）、操作帯Y6..47（約211）、BOX中央上輪郭Y12（198）、下輪郭Y41..42（207,204）、リスト境界Y48..51（208,192,213,211）、背景Y52以降229。文字・アイコンはY10..44かつRGB各成分100未満：プレイリストX26..98 Y20..34、コナンX119..169 Y21..34、左矢印X263..277 Y25..29、メニューX297..319 Y20..32、メディアソースX328..409 Y20..34、メディアX430..479 Y20..34、右矢印X545..558 Y25..29、更新X578..601 Y19..34。リスト境界込みY6..51を視覚帯とした場合、ラベル上14下17、メニュー上14下19、更新上13下17。境界の取り方には視覚上の判断を伴う。R92で浮動root上端5→8論理pxのみ変更、125%なら約3.75画素増加予測。製品SHA d63d84b905a872cb48112fe81e6bba8660673738、branch r92-upper-visual-center、workflow main 7e7d75a5f6c8e1f355882de5092eb575c49b9d24、.github/workflows/r92-windows.yml。逆差分・再取得一致。手動ビルド待ち。実機未確認、合格未確定。R91/R90候補および既存正本保持。他の修正は行わない。


## R92ビルド成功（2026/12/10）
Run 48522465697、job 149068493275、product d63d84b905a872cb48112fe81e6bba8660673738、workflow main 7e7d75a5f6c8e1f355882de5092eb575c49b9d24。既存全試験・再生回帰・編集ガード・Windowsビルド・パッケージハッシュ検証成功。Artifact 16392916906、PlaylistDeck-R92-Windows.zip、802138 bytes、外側SHA256 A48D263B97BD052D45BDC2EE286E8C12D91408E91958790F30B3554DDB8007F2、期限2026-12-17T10:14:29Z。メインRYZEN3900 D:\Downloadsから停止済みC:\OBS_SubBackupのみ更新予定。DLLハッシュ・実機描画未確認。上段の実描画範囲を基準としユーザー承認後に次の修正へ進む。R91不合格、正式R80と成功候補R84を保護。


## R93上段コンパクト化候補（2026/12/10）
ユーザーはR92画像の上下バランスをほぼ均等と評価、全体の余白が少し広いと指摘。上下各2論理px縮小を承認。元画像 image(20261210-102519).webp を実際にPIL/NumPyで読み込み（626×87）。X=150..239 RGB中央値：Y12=236、Y13=212（帯開始）、Y23=198（BOX上枠）、Y52=197（下枠）、Y59=192（リスト枠最濃）、Y63=228（リスト背景開始）。RGB各成分100未満・Y14..56でプレイリストラベルX26..97 Y30..44、メニューX295..319 Y31..43、ソースラベルX327..409 Y30..44、更新X577..601 Y30..45。境界をリスト背景開始まで含めるかで上下差が変わるため、ユーザー視覚評価を優先しR92比同量縮小。R93 product cdfd8a2a8bfa88b84a3d78aa312b2ef4919e0df4、branch r93-compact-upper-band、workflow main 53815736159c2fe6766127bfedf84fb56a714f16、.github/workflows/r93-windows.yml。R92から浮動root上端8→6、上段とリストを既存レイアウト内の縦サブレイアウトにまとめ当該間隔のみ3→1（浮動時）。ドック時の既存寸法・他の間隔・タイトル高さ・BOX・アイコン・再生処理は維持。逆差分・再取得一致。125%DPIで上下各約2.5画像px縮小予測。実機未確認、手動ビルド待ち。次は上段画像で承認を得る。他の修正は行わない。


## R93ビルド成功（2026/12/10）
Run 48529003367、job 149091207786、product cdfd8a2a8bfa88b84a3d78aa312b2ef4919e0df4、workflow main 53815736159c2fe6766127bfedf84fb56a714f16。既存全試験・再生回帰・編集ガード・Windowsビルド・パッケージハッシュ検証成功。Artifact 16397379095、PlaylistDeck-R93-Windows.zip、802898 bytes、外側SHA256 EF7D91E03B8E61C3486F411F5831928F6ABFB347B9C5FA631732396648220EE0、期限2026-12-17T10:52:02Z。メインRYZEN3900 D:\Downloadsから停止済みC:\OBS_SubBackupのみ更新予定。実機描画・配置DLLハッシュ未確認。上段のコンパクト化と視覚的余白の均衡を確認し承認後に次対象へ進む。R80正式版・既存成功候補保持。


## R93上段承認・R94下部再生中表示候補（2026/12/10）
ユーザーはR93上段画像確認後「じゃあつぎ」と指示し、上段のコンパクト化を承認。R93上段寸法を維持。追加改善の従来4件中3件成功、新規6件中上段1件成功として合計4/10（配色・中央フォーカス・外枠等の未確認事項は完了扱いしない）。R93配置DLL SHA未取得。R94はR93 product cdfd8a2a8bfa88b84a3d78aa312b2ef4919e0df4を基礎に下部再生中表示のみ変更。元画像 image(20261210-091421).webp を実際にPIL/NumPyで読み込み611×46、Y0..35、B-R>35かつB-G>12、X19..33でY15..28（14px）、X39..94でY15..30（16px）、X100..334および370..594でY16..33（18px）。JPEG等の圧縮・色抽出閾値に依存する描画範囲。OBSのQSS上書きと早期固定高さが拡大不明瞭の候補原因であり未確定。R94はNowPlayingLabelとNowPlayingStateLabelにローカルQSS font-size:16px; font-weight:700; を指定し、状態更新でQSSを色指定に上書きする処理を除去（両paintEventで既存accentを使用）、state固定高さを除去し両sizeHintをfontMetrics().lineSpacing()に揃える。既存青色・再生マーク・スクロール処理・通常文字・リスト行の描画・上段寸法は変更なし。目標約10%強調に対する実際の変化は未確認。product 4d6e38480213b5c9be9b58ebd58136018be2420c、branch r94-now-playing-emphasis、workflow main e71b06109fce914491283a22f2e22d9cb26c2c37、.github/workflows/r94-windows.yml。逆差分・再取得一致、手動ビルド待ち。次は予備OBSのみで下部再生中文字の実描画・見切れ・上下余白を確認。R93上段承認、R80正式版保持。


## R94ビルド成功（2026/12/10）
Run 48534059057、job 149108634799、product 4d6e38480213b5c9be9b58ebd58136018be2420c、workflow main e71b06109fce914491283a22f2e22d9cb26c2c37。既存全試験・再生回帰・編集ガード・Windowsビルド・パッケージハッシュ検証成功。Artifact 16401180560、PlaylistDeck-R94-Windows.zip、798397 bytes、外側SHA256 A4C723306B19EBC347C5F7B99F4D33982B6607A473760ABA7C7174F0F6DBE94B、期限2026-12-17T11:20:22Z。メインRYZEN3900 D:\Downloadsから停止済みC:\OBS_SubBackupのみ更新予定。実機描画・配置DLLハッシュ未確認。下部再生中表示の強調・見切れ・余白を確認し、承認後に次対象へ進む。R93上段承認済み寸法と既存正本を保持。


## R95再生中背景候補（2026/12/10）
R94実機画像で拡大は目視確認できたがシーク白ハンドルへの接近をユーザーが指摘。拡大を撤回し元サイズ、既存ウェイト・青色維持、濃い背景B案#363C46を優先する方針を承認。必要時のみ太字追加を検討。下段は再生中表示、シーク、再生操作、管理アイコンの4行として扱い、均一寸法よりコンパクトさ・実描画余白・操作性優先。上段R93成功設定は維持。下段余白圧縮は今回背景確認後の別対象とする。R95 product 51edcb7b62bfa0c100c1155fa6eb32481a92af4b、branch r95-now-playing-background、workflow main 6195a1430bb3246b66c1dbbadeb96530c815342d、.github/workflows/r95-windows.yml。R94を親とし、R84の元フォント設定（QFont titleFont=nowTitle_->font(); setBold(true); 両ラベルsetFont）を再利用。NowPlayingBand QWidgetに局所背景#363C46、角丸2論理px、左右2px内余白、再生・一時停止時のみ背景表示、停止中透明。状態変化時のみQSS変更、既存描画青色とスクロール処理維持。シークとの間2論理px追加。逆差分・再取得一致。手動ビルド待ち、実機フォント寸法・背景コントラスト・干渉・停止表示・テーマ適合未確認。R94の拡大は最終承認せず、進捗4/10維持。R93上段承認済み・R80正式版保持。

## R80本番系チャプター終了時刻補完候補（2026/12/27）
本番R80 SHA 05184927bfb50742684fceb715b963603c7cc773を基礎に独立分岐。R95等のメイン側UI候補を書き換えない。候補 r80-chapter-end-fallback / 4682c8a596da2d09768490e3084e7213c17ec8b9。R80のSeekPreview.cppのpollChaptersがend<=startで全件破棄する原因を確認。6秒の無音合成MKV（3章）からChapterTimeEndだけを除去し、R80相当の -nofind_stream_info 付きffprobe 7.1.6で各end=-9223372036854775808、通常ffprobeでは2000/4000/6000msを再現。対象4ファイル SeekPreview.cpp/.hpp、src/core/ChapterTiming.hpp、tests/test_dock_behavior.cpp。欠落endのみ次章開始または既存実再生時間で補完、共通ms尺度、明示end・不正範囲拒否・上限256章・既存ffprobeコマンド・Job Object等の制限・既存スキップ条件は維持。12件の補完/拒否ケースをC++17で独立実行PASS（Qt/OBSプラグイン全体・Windows既存全試験は未実行）。4ファイル取得一致。手動workflow .github/workflows/r80-chapter-fix-windows.yml main d3ba19f508a7ada1e2496dba0a30a6d9a28b924f（R80既存workflow流用、製品SHA固定、手動のみ）。未起動・未ビルド・未実機。第1期第7話等のマーカー/既存終了付きMKV/スキップの予備確認が必要。第2期はローカル動画12本の実測後、チャプター追加のみ（再エンコードなし、配信中ファイル変更なし）。今回完了0/2。ユーザーのビルド実行待ちと第2期の独立調査を分離。正本変更なし。

## 第2期全12話のサブPC実解析（2026/12/27 JST）
RYZEN3700Xの対象12 MKVを読み取り専用で実査。各章0件、長さ1430.024～1430.250秒。MKVToolNix mkvpropedit、ffmpeg/ffprobe存在確認。書込権限なしのためファイル改変未実施。OPは2話87～177秒を基準に、音声特徴照合および3秒ずつの映像先頭側・末尾側照合（全12話、32×18灰度平均差最大1.13/255、位置補正±0.4秒）を実施。OPの秒単位候補（話:開始–終了秒）：1:133–223、2:87–177、3:102–192、4:41–131、5:42–132、6:169–259、7:99–189、8:116–206、9:119–209、10:156–246、11:37–127、12:79–169。ED1～10は音声・映像共通、約1330–1420秒（第1/3/7/8話の冒頭サンプルは差あり、終盤共通差0.13以下）。第11話は別映像のED、1329.8秒は本編、1330秒にED映像、1420秒はED、1422秒には次回タイトル。第12話は別映像のED、1294.0秒でクレジット映像開始、1383.8秒前後で終わり本編再開、1418秒も本編。最終話にはED後本編の独立章が必須。通常話も末尾を一括スキップせず終端境界と視聴設定を確認する。秒単位の候補は挿入前に必要範囲のみ最終確定する。再エンコードしない。現行OBS・動画変更なし。書込許可のあるサブPC接続後、まず非再生の1本へmkvpropeditでチャプターのみ挿入し、ffprobeで章名/時刻、ストリーム構成、再生確認後に残りへ順次適用。元ファイルの削除・再エンコードなし。第1期R80候補の手動ビルドと実機確認は別工程として維持。確認済み完了0/2。

## R80 ChapterFix 手動ビルド実行（2026/12/27）
本人がメインPCから手動起動。Run 52077791923 / job 161027114831、対象製品SHA 4682c8a596da2d09768490e3084e7213c17ec8b9、workflow main d3ba19f508a7ada1e2496dba0a30a6d9a28b924f。既存coreテスト構築・再生回帰・編集ガード・全既存suite成功、OBS/Qt依存取得中。Windowsプラグイン完成・ZIP・実機確認未完。サブPC再接続も読み取り専用。動画変更なし。重複起動しない。

## 両PCの現行DLL再照合（2026/12/27）
読み取り専用の実ファイルSHA256照合。メインRYZEN3900: OBS_Main=R84 (F209B5C7ED155FE2676041866C0DD1BFE5E5AD46849397156EA49917254BE5EA)、OBS_SubBackup=R94 (0756BF9000992CF80F47EED6B8B426720475CB6869B23370C0B0105462656924)。R94 D:\Downloads既存ZIPの外側SHA A4C723306B19EBC347C5F7B99F4D33982B6607A473760ABA7C7174F0F6DBE94B と内側両DLL SHA一致をメモリ内読取で確認。OBS_Sub_Conan/Long/Mix1/Mix2/NewおよびOBS_Testの6本体=R80。サブRYZEN3700X: 既存8本体全件R80 SHA F3705A33CF1D08EF9E716F4D427746A059FCA8C88D8FDFF06E6A06F2AA0E80DF。配置実物の確認でありロード中DLLは未照合。R95は候補、対象workflowの手動runなし、未採用。R80 ChapterFixをR84/R94に直接上書きしない。それぞれの成功コードを保護し、メイン系へのチャプター修正移植は改めて指定対象の範囲で実施。既存10項目リスト保全、実機合格と候補を区別。両PCで設定・DLL・配信変更なし。

## R80 ChapterFix ビルド成功・次の本人希望（2026/12/27）
Run 52077791923 / job 161027114831 success。全既存core試験・再生回帰・編集ガード・Windowsビルド・パッケージ照合成功。Artifact 17963646639 PlaylistDeck-R80-ChapterFix-Windows.zip、788627 bytes、外側実測SHA 9301EEB8F5A161DB555E6A8A162F2C329845AC136C1703C7294D074C5A6C2402、内側SHA 4B1C567D52864B1BB9F82CB702F1D0F0EC05F9264C950E1330A8B9FB11CF9BCF、一致したDLL2箇所SHA 851B12BD6691570E41EF885372A34898C92B8356CB31FE193B0F3FAF3D58BC1A。Library libfile_1ad5f03f8f6c8191a782b5d2e5f77da6 保存成功。未配置・未実機。既存R80/R84/R94保護。
本人はシーンを離れた位置から戻って再開するレジュームと、再生中行の中央フォーカスも希望。R84のSeekPreview.cpp/.hpp、MediaSourceController.cpp/.hpp、PlaylistDock.hpp、対象テストはR80と同一。R88中央フォーカスの既存applyPlayback差分はR84の該当ブロックと一意一致し逆差分一致を確認（未登録・未ビルド）。R84正式稼働経験のあるメイン本番を統合候補の基礎としR94/R95未確認UI改良は別に保持する案。OBS 33.0.3公式FFmpegソースで restart_on_activate の既定true、deactivateで停止・activateで再起動を確認。サブ本番5個の保存済みメディア設定でLongのみ明示false、他4は既定値。close_when_inactiveは全件既定。R80のprogramLayoutChangedはステージング処理のみ、10秒間隔再生記録はあるがシーン離脱時に停止位置を自動復帰する処理はない。restart_on_activate=falseにするだけでは隠れている間も再生が続く。追加実装は同じソースが現行Programから離れた時だけ再生中なら一時停止し戻ったら自動再開、手動一時停止・明示停止・別動画/別ソース・ステージング/共有ソースを保護、対応native設定との整合を限定実機で確認する方針。現時点は調査と既存コード照合のみ、設定変更なし。R80修正候補を先に保存し、追加範囲確定後に共通候補・実機確認へ。第2期動画の挿入は書込権限不足で未実施。

## R96 全残存要望統合候補（2026/12/27 JST）
本人「直せる、実装できるもんは全部」により明示済み対象を一括統合。R95 51edcb7b62bfa0c100c1155fa6eb32481a92af4b を候補の親とする（R95未実機・正本昇格なし）。R80/R84/R94本番・検証資産保護。候補 branch r96-integrated-playback / 63615fff271ec6079438239117a4e92a2b3fa256、手動workflow .github/workflows/r96-integrated-windows.yml main 28b1c6e70e3490616c8f8530298c0754809c7c43、製品SHA固定・既存35分/並列2・OBS 33.0.3・依存キャッシュ・全core試験・パッケージ検証維持。初回候補 a82ecef41cd79bbc50f73e5356165006196c9094 は翻訳整合修正前なのでビルド対象から除外。run未起動。
- R82–R95累積修正（外部末尾追加、内部行移動表示、右クリック整理、明暗文字、再生中中央フォーカス、上段余白、控えめな枠、タイトル高さ、下段表示など）維持。R94の拡大不合格はR95元サイズ復帰/局所背景候補を継承。実機合格は既存4/10のまま。スナップ/Deck間吸着・重複防止・コピー貼付・時間取得・イベント頻度最適化の現行実装確認、再実装不要。実機の表示寸法・スナップ精度・負荷等は未確認。
- R80 ChapterFixの終了欠落補完4ファイルを移植、OP/ED保持規則をSeekPreview共通skipCandidateに追加。同じマーカー判定と自動skip判定を使用。Deck別の設定でフルパスの一部|OP;第12話.mkv|ED;別作品|OP,ED 形式、大小区別なし、空は従来通り。8192文字・最大128有効規則、通常・番号付きOP/Opening/オープニング/ED/Ending/エンディング対応。ファイル加工なし。
- opt-inのシーン復帰時途中再生（既定OFF）。ローカルOBS標準FFmpegメディアソースで restart_on_activate=false / close_when_inactive=false が必要。DeckはOBS側native設定を変更しない。Program離脱時に再生中の同一ファイルのみ一時停止、復帰時にDeckが保留した一時停止のみ再開、手動操作・停止・別ファイル・別source・既存ステージ優先。既存frontendイベントを使用、新タイマーなし。SceneResumeの判定は既存isInProgram（グループ再帰・Program判定）を再利用、トランジション・入れ子scene・外部OBS操作時の実機挙動は未確認。
- 新規3判定のC++17独立実行42アサーション全PASS（実際の追加doctestコードから抽出、g++ -Wall -Wextra -Werror）。初期16ファイル再取得一致、続いて全10localeとtools/locales.json再取得11ファイル一致。既存のToast.Duplicate/Toast.Duplicatesを正本翻訳表へ同期し全従来文字列・順序維持、294キー×10localeの欠落/placeholder静的確認0件。Qt/OBS統合ビルドと既存全test suiteは未実行（Windows CIが次工程）、実機未確認。
- OBS 33.0.3公式 shared/media-playback/media-playback/decode.c mp_decode_init が av_find_best_stream(m->fmt,type,-1,-1,NULL,0) を利用。日本語音声優先は標準Media Sourceに公開トラック指定がなくDeck単独で安全な直接実装不可。OBS本体置換や無断ファイル再muxはしない。必要なら対象動画の既定トラック設定を個別検討。
- 第2期動画12本の章挿入はサブPC書込権限なしにつき未実施。前節の候補時刻は保持、精密境界の確認と非再生1本の試験が必要。動画改変なし。第1期R80単独候補ZIPは既にLibrary保存、R96では別途一体のZIPを提供予定。R96 Windows成功後、Artifactと外側/内側/両DLL SHA照合、予備C:\OBS_SubBackupのみ既存成功方式で更新、シーン復帰/保持ルール/第1期chapter/累積UIと現行機能を確認してから正式正本確定。本番更新・設定変更・動画変更・無断ワークフロー起動なし。既存10件4/10、チャプター2件0/2、追加resume・保持2件0/2実機完了（母数別）。Windowsビルドの本人手動起動が次。

## R96 Windowsビルド成功・検証用ZIP提供（2026/12/27 17:29 JST）
本人による手動run 52081255880 / job 161038302077 success。製品63615fff271ec6079438239117a4e92a2b3fa256、workflow main 28b1c6e70e3490616c8f8530298c0754809c7c43。既存core試験全件、再生回帰、編集ガード、OBS依存解決、Windowsプラグインコンパイル、パッケージ照合成功。Artifact 17964084781、PlaylistDeck-R96-Integrated-Windows.zip、813565 bytes、外側実測SHA256 3346783890FD7B99BF5A9B678920FD2640FA0C68098E2F648025A34BAACE8810（GitHub digest一致）、内側814840 bytes SHA E32150FEA22058A5A9A2A48300FA0E161CD742F396B828634629DEBE766F1DC0（同梱SHA256.txt一致）。両DLL 918528 bytes SHA 953B3856FE9C2A4EF4D94ADD26B000951F4D07A48C45CEBE88639714EDB6CEBC 一致。外側/内側CRC検査成功、全10locale確認、JA新規2設定キー存在。Library libfile_628ceda73c908191bb0d603e5b0ef297 保存成功。実機未配置・未起動、既存R80/R84/R94保護、実機確認4/10・チャプター0/2・追加2件0/2維持。
次はメインRYZEN3900のD:\Downloadsに同ZIPを保存、**停止済み予備 C:\OBS_SubBackupのみ**を既存更新方式で更新。現在のR94 DLL固有SHA 0756BF9000992CF80F47EED6B8B426720475CB6869B23370C0B0105462656924 と照合し異なる場合は停止。配信中本番、設定、プレイリスト、動画変更なし。PowerShellはR79/R80成功方式を流用し対象単独、外側/内側/両DLL既知ハッシュ検証、11対象ファイルの既存バックアップ/更新後ハッシュ/失敗時復元。未実行のため成功コマンド扱いしない。通常権限で予備を起動し、チャプター・OP/ED保持・レジューム（標準メディア設定2項目OFF）・中央フォーカス・既存UI/操作を実機確認。第2期章挿入は未実施。
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3900'){throw 'Wrong PC'}; $r='C:\OBS_SubBackup'; $z='D:\Downloads\PlaylistDeck-R96-Integrated-Windows.zip'; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh='953B3856FE9C2A4EF4D94ADD26B000951F4D07A48C45CEBE88639714EDB6CEBC'; function CheckStopped{if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){throw 'TEST OBS RUNNING OR PATH UNKNOWN'}}; CheckStopped; if((Get-FileHash -LiteralPath $z).Hash -ne '3346783890FD7B99BF5A9B678920FD2640FA0C68098E2F648025A34BAACE8810'){throw 'ZIP SHA256 mismatch'}; if((Get-FileHash -LiteralPath "$r\$d").Hash -ne '0756BF9000992CF80F47EED6B8B426720475CB6869B23370C0B0105462656924'){throw 'Existing R94 DLL mismatch'}; $t=Join-Path 'D:\DevWork\Temp' ('R96_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'D:\DevWork\Archive' ('BeforeR96_'+(Get-Date -Format yyyyMMdd_HHmmssfff)); try{New-Item -ItemType Directory -Path $t -Force | Out-Null; Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; if((Get-FileHash -LiteralPath $i).Hash -ne 'E32150FEA22058A5A9A2A48300FA0E161CD742F396B828634629DEBE766F1DC0'){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File -Filter '*.ini' | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); if($files.Count -ne 11){throw 'Package count mismatch'}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(!(Test-Path -LiteralPath $q -PathType Leaf)){throw "Existing file missing: $q"}; $v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Backup verification failed'}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host "R96 UPDATE SUCCESS: $r; DLL SHA256: $dh; BACKUP: $b" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; Copy-Item -LiteralPath $v -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Restore verification failed'}}; throw}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## R97 配信ステータス配置選択候補（2026/12/27 JST）
本人「配信中とかのステータスを枠名のとなりに表示するか今みたいに右に固定するか右クリメニューとか設定で変更できるように」。直前メイン実物確認：C:\OBS_SubBackup=R94 SHA 0756BF9000992CF80F47EED6B8B426720475CB6869B23370C0B0105462656924、OBS33.0.3、R96 ZIP D:\Downloads外側一致、10locale存在、予備最終ログ正常終了。全プロセス確認は読取sandbox制約のため不成立、本人停止申告あり。更新未実施。R96ビルド成功品を基礎に単独追加、R80/R84/R94/R96保持。
- branch r97-stream-status-placement、product e52de2ae5514d3b6ad28c50639fff03856ec29a2（親R96 63615fff271ec6079438239117a4e92a2b3fa256）、workflow .github/workflows/r97-stream-status-windows.yml、main d6cf5f51c7926e0675331cb2f5083a398e2244be、手動のみ・同既存CI・製品SHA固定・出力PlaylistDeck-R97-StreamStatus-Windows。
- DeckSettings streamStatusByProfile bool既定false、読み書き同一キー。設定→プレイリストの表示→配信ステータスの表示位置（右側に固定／枠名の隣）。プレイリスト右クリックにも同じ選択サブメニュー、選択時即反映・保存、設定キャンセルは従来維持。浮動タイトルバーの既存rowのみ変更。右固定は既存profile stretch 1、間隔/slider/close/statusの色・状態取得そのまま、隣はprofile自然幅（狭幅時は従来elide維持）・status直後に余白を移動。追加タイマー・再生変更・ネットワークなし。タイトルバー自身の右クリック既存操作は変更しない。
- 変更18ファイル再取得一致、追加18項目ソースガードの等価静的判定すべて一致、297キー×10locale欠落/placeholderなし・既存全翻訳保持・refreshStreamStatus本体R96と完全一致。Qt/OBS Windowsビルド・実機描画/切替/保存・狭幅/DPI/theme/通常配信操作は未確認。既存4/10・チャプター0/2・追加2件0/2維持、新規表示位置0/1実機確認別枠。R96の実機適用前ならR97のビルド成功を待ち、R97 ZIP確定後に予備だけ更新する。R96の旧更新コマンドはR97に流用不可。現行設定/配信/動画変更なし、無断runなし。

## R97 Windowsビルド成功・検証用ZIP提供（2026/12/27 17:56 JST）
本人手動run 52084087978 / job 161047402832 success。製品 e52de2ae5514d3b6ad28c50639fff03856ec29a2、workflow main d6cf5f51c7926e0675331cb2f5083a398e2244be。既存core試験・再生回帰・編集ガード・全suite（R97追加検査含む）・OBS依存・Windowsプラグインビルド・ZIPパッケージ照合成功。Artifact 17966225927、PlaylistDeck-R97-StreamStatus-Windows.zip 817334 bytes、外側SHA 3644A359B78673A5241D161997222053AFEA80B6C7C8CC4B9CB436A0FFF965AC（GitHub digest一致）、内側818768 bytes SHA EA12E6B8FDB788E84A6DF953E5C27A54A7D92EB14E9FFBBDF7457E1CD4906891（manifest一致）、両DLL 922624 bytes SHA 82920F201208C9E926E00741FAF9C9F0DE45D338191EF9C781B84DB8BD045F59 一致。外側/内側CRC正常、全10locale 新規3設定キーならびにR96 2設定キー収録確認。Library libfile_0c06dba22b848191a893c89d51acaad5 保存成功。R97未配置・未起動・実機確認待ち。R96成功品は維持、配信中本番・設定・動画変更なし。既存4/10、新規チャプター0/2、resume/保持0/2、追加表示位置0/1実機維持。
次：メインPC RYZEN3900 D:\DownloadsにR97 ZIP保存。停止済み予備 C:\OBS_SubBackupのみ更新。R94またはR96が配置されている場合だけ受け入れ、他のDLLは拒否。更新手順はR96候補に提示した既存成功方式のハッシュ/バックアップつきコマンドをR97の実物SHAで差替え、未実行。実機確認：右クリックと設定から位置切替→保存・再起動保持、幅変更で枠名省略、配信状態・slider・close維持、R96累積機能の確認。第2期章挿入・日本語音声優先未了。
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3900'){throw 'Wrong PC'}; $r='C:\OBS_SubBackup'; $z='D:\Downloads\PlaylistDeck-R97-StreamStatus-Windows.zip'; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh='82920F201208C9E926E00741FAF9C9F0DE45D338191EF9C781B84DB8BD045F59'; function CheckStopped{if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){throw 'TEST OBS RUNNING OR PATH UNKNOWN'}}; CheckStopped; if((Get-FileHash -LiteralPath $z).Hash -ne '3644A359B78673A5241D161997222053AFEA80B6C7C8CC4B9CB436A0FFF965AC'){throw 'ZIP SHA256 mismatch'}; if((Get-FileHash -LiteralPath "$r\$d").Hash -notin @('0756BF9000992CF80F47EED6B8B426720475CB6869B23370C0B0105462656924','953B3856FE9C2A4EF4D94ADD26B000951F4D07A48C45CEBE88639714EDB6CEBC')){throw 'Existing R94/R96 DLL mismatch'}; $t=Join-Path 'D:\DevWork\Temp' ('R97_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'D:\DevWork\Archive' ('BeforeR97_'+(Get-Date -Format yyyyMMdd_HHmmssfff)); try{New-Item -ItemType Directory -Path $t -Force | Out-Null; Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; if((Get-FileHash -LiteralPath $i).Hash -ne 'EA12E6B8FDB788E84A6DF953E5C27A54A7D92EB14E9FFBBDF7457E1CD4906891'){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File -Filter '*.ini' | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); if($files.Count -ne 11){throw 'Package count mismatch'}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(!(Test-Path -LiteralPath $q -PathType Leaf)){throw "Existing file missing: $q"}; $v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Backup verification failed'}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host "R97 UPDATE SUCCESS: $r; DLL SHA256: $dh; BACKUP: $b" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; Copy-Item -LiteralPath $v -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Restore verification failed'}}; throw}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## R97実機更新・R98枠名幅修正候補（2026/12/27 JST）
本人PowerShell成功出力によりメインRYZEN3900 C:\OBS_SubBackup のR97更新11ファイル・DLL SHA 82920F201208C9E926E00741FAF9C9F0DE45D338191EF9C781B84DB8BD045F59・バックアップ D:\DevWork\Archive\BeforeR97_20261227_193338358 確認。直前節のR97コマンドは成功済み。CLaunch OBS予備左下Deck検証から起動、画像でDeck表示・右固定の【TV】、隣接切替成功を確認したが余白があるのに【…】となる不具合。正式昇格なし。R98本人「やれ」承認。R97親から src/plugin/PlaylistDock.cpp の隣接時サイズポリシー Maximum→Preferred、sizeHint幅を既存hintと完全名幅＋margin＋2の最大値に変更。逆差分でR97完全一致。原因仮説は幅計算/レイアウト制約、実機未確認。branch r98-profile-width product 7b00f1c4b96550edcbcdc5926f29d2e681f95bed、main workflow 39008015e43e014b32b2ec5f9e09b101d2a3e132 .github/workflows/r98-profile-width-windows.yml 手動のみ、既存CI維持。未ビルド・未実機。次は本人手動run、成功ZIP取得・照合、停止済み予備R97から更新、隣接/右固定・幅変更・保存確認。既存4/10、追加機能の実機未確認項目維持。本番・動画変更なし。

## R98 Windows成功（2026/12/27）
Run 52098494492 job 161093673100 success、全既存試験・Windows・package成功。Artifact 17971358269、外側/内側CRC・SHA・両DLL一致、10locale。実機未確認。予備R97のみ更新、正式昇格なし。次のコマンド未実行。
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3900'){throw 'Wrong PC'}; $r='C:\OBS_SubBackup'; $z='D:\Downloads\PlaylistDeck-R98-ProfileWidth-Windows.zip'; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh='0623B38798FD053FD83464C9D9C5FE26D8DF5EE98C14F152FF9CED01F5790F00'; function CheckStopped{if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){throw 'TEST OBS RUNNING OR PATH UNKNOWN'}}; CheckStopped; if((Get-FileHash -LiteralPath $z).Hash -ne '3EC87983F075BDE218D9BEE51EE57C754F42A98CD8713E84EEAB31FB5ED4C38E'){throw 'ZIP SHA256 mismatch'}; if((Get-FileHash -LiteralPath "$r\$d").Hash -ne '82920F201208C9E926E00741FAF9C9F0DE45D338191EF9C781B84DB8BD045F59'){throw 'Existing R97 DLL mismatch'}; $t=Join-Path 'D:\DevWork\Temp' ('R98_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'D:\DevWork\Archive' ('BeforeR98_'+(Get-Date -Format yyyyMMdd_HHmmssfff)); try{New-Item -ItemType Directory -Path $t -Force | Out-Null; Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; if((Get-FileHash -LiteralPath $i).Hash -ne '7639CC8F1D15A6C20495EC33B231EFE146E32E1D59FE3711CC0066FAF5D0A1B8'){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File -Filter '*.ini' | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); if($files.Count -ne 11){throw 'Package count mismatch'}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(!(Test-Path -LiteralPath $q -PathType Leaf)){throw "Existing file missing: $q"}; $v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Backup verification failed'}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host "R98 UPDATE SUCCESS: $r; DLL SHA256: $dh; BACKUP: $b" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; Copy-Item -LiteralPath $v -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Restore verification failed'}}; throw}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## R98予備OBS更新成功（2026/12/27）
本人PowerShell成功出力: C:\OBS_SubBackup、DLL SHA256 0623B38798FD053FD83464C9D9C5FE26D8DF5EE98C14F152FF9CED01F5790F00、バックアップ D:\DevWork\Archive\BeforeR98_20261227_200445113。直前節の更新コマンド成功報告あり。次はCLaunch Deck検証を二重起動せず起動し、枠名隣接表示と右固定、幅変更、設定保持を確認。実機表示未確認、正式昇格なし。本番更新なし。

## R98隣接表示成功・R99余白候補（2026/12/27）
本人画像で【TV】完全表示・隣接表示成功。右固定・幅変更は未確認。本人が文字間隔のバランス改善を承認。R99 branch r99-title-spacing commit 9e2f1829e795b42e855f7fe3c243b3d575eaf7e2。隣接時タイトル間隔5論理px、枠名後追加6論理px、右固定は既存全角相当と追加0。見た目の実測値ではない。手動workflow .github/workflows/r99-title-spacing-windows.yml。未ビルド・未実機。R98予備稼働維持、本番未変更。次は手動ビルド、ZIP照合、予備更新、両表示確認。

## R99 Windows成功（2026/12/27）
Run 52099545484 job 161097011942 success、Artifact 17972082506。外側・内側SHA、CRC、両DLL一致、10 locale確認。R98予備から更新予定、実機未確認。以下未実行。
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3900'){throw 'Wrong PC'}; $r='C:\OBS_SubBackup'; $z='D:\Downloads\PlaylistDeck-R99-TitleSpacing-Windows.zip'; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh='ED235DA52D7D09496CE02BD25B569CE9DCD01F7BC08873837652A5B56AF70DC9'; function CheckStopped{if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){throw 'TEST OBS RUNNING OR PATH UNKNOWN'}}; CheckStopped; if((Get-FileHash -LiteralPath $z).Hash -ne '2118684014161B442FC1D74ECCA4AA632922E4C8CF6799688CD6C2B42C9C63E4'){throw 'ZIP SHA256 mismatch'}; if((Get-FileHash -LiteralPath "$r\$d").Hash -ne '0623B38798FD053FD83464C9D9C5FE26D8DF5EE98C14F152FF9CED01F5790F00'){throw 'Existing R98 DLL mismatch'}; $t=Join-Path 'D:\DevWork\Temp' ('R99_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'D:\DevWork\Archive' ('BeforeR99_'+(Get-Date -Format yyyyMMdd_HHmmssfff)); try{New-Item -ItemType Directory -Path $t -Force | Out-Null; Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; if((Get-FileHash -LiteralPath $i).Hash -ne 'BF16DC841DF120699CF9D9E18BE80ED53E4E72AA9969DDC3AA600DCCDD8E9315'){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File -Filter '*.ini' | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); if($files.Count -ne 11){throw 'Package count mismatch'}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(!(Test-Path -LiteralPath $q -PathType Leaf)){throw "Existing file missing: $q"}; $v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Backup verification failed'}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host "R99 UPDATE SUCCESS: $r; DLL SHA256: $dh; BACKUP: $b" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; Copy-Item -LiteralPath $v -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Restore verification failed'}}; throw}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## R99予備更新・隣接表示確認（2026/12/27）
本人出力 R99 UPDATE SUCCESS C:\OBS_SubBackup DLL SHA256 ED235DA52D7D09496CE02BD25B569CE9DCD01F7BC08873837652A5B56AF70DC9、バックアップ D:\DevWork\Archive\BeforeR99_20261227_201747893。直前節更新コマンド成功。本人画像 image(20261227-111817).webp で Playlist Deck 【TV】 ● 配信停止中 の隣接表示、枠名完全表示、余白改善を視認。右固定・幅変更・本人デザイン最終承認は未確認。正式昇格なし。本番変更なし。

## R99配信状態位置・余白修正成功（2026/12/27）
本人画像 image(20261227-111847).webp で右固定表示、【TV】完全表示、スライダー配置を確認。前節の隣接表示と合わせ位置調整1/1成功、既存固定母数5/10（50%）。R99を当該修正の成功正本とする。幅変更・長い枠名・実配信状態・他の未確認機能は個別PASSにしない。全体正式配布版昇格なし。本番未変更。次対象は本人指定に従う。

## R100枠名位置統一候補（2026/12/27）
本人右固定も枠名左寄せ修正指示、その他「多分大丈夫」は暫定運用許容、未確認をPASSにしない。R99成功正本から両モードタイトル間隔5論理pxに統一。branch r100-profile-alignment commit 3a6aa105165959027aa8dc6bb180230c0b4298cd、手動workflow .github/workflows/r100-profile-alignment-windows.yml。未ビルド、未実機。R99予備維持、本番未変更。次は手動ビルド、ZIP照合、予備更新、両モード枠名位置確認。

## メインPC検証OBSシーン統合（2026/12/27）
本人承認で C:\OBS_Main\config\obs-studio\basic\scenes\リアタイ.json の25 sources/5 scenesを C:\OBS_SubBackup\config\obs-studio\basic\scenes\アニメ.json の20 sources/9 scenesへ追加した別コレクション アニメ統合.json（1572697 bytes）を作成。重複4ソースは追加側に（メイン）を付与、UUID維持、scene itemsの名前参照を更新。45 sources/14 scenesおよびUUID/name参照検査成功。元ファイル・配信設定変更なし。本人画像 image(20261227-112739).webp で検証OBSのアニメ統合/通常シーン/メディア（メイン）の映像と音声メーター表示、配信停止を確認。全シーン個別動作未確認。R99維持、次はDeckのメディア（メイン）選択・動画再生・下段表示と中央フォーカス等の残確認。R100ビルドは残確認後。

## R99レジューム実機成功（2026/12/27）
RYZEN3900 C:\OBS_SubBackup アニメ統合、通常シーン、メディア（メイン）をDeckで選択。本人画像でDeckとOBS再生8秒一致。Deckのシーン復帰時に途中から再生ON、OBSソースのアクティブ時再開OFF、非アクティブ時ファイル閉じるOFF。通常→お知らせ→通常で本人『元の再生位置から再開した』。追加2件中1件成功。手動停止・一時停止維持は未確認。チャプターマーカーON指示、自動スキップOFF、保持欄空欄。中央フォーカスは30番選択画像で下部に残り、設定・発動条件の確認が必要。R100未ビルド。


## R99残確認・R100統合修正候補（2026/12/27 20:56 JST）
- R99はメインRYZEN3900 C:\OBS_SubBackup / アニメ統合で検証中、DLL SHA256 ED235DA52D7D09496CE02BD25B569CE9DCD01F7BC08873837652A5B56AF70DC9、R99 ZIP Library libfile_d3645f56d9b481918fa782dd760014c6。メイン本番・サブ本番や元シーンコレクションを変更しない。
- 本人確認：通常→リアタイ等の離脱→通常で元位置から再開成功。リアタイ中に別ファイルをダブルクリックして通常へ戻る既存手動変更も本人「うんOKだ」。中央フォーカスは35番前後の画像と本人確認で成功。チャプターマーカー／Intro自動スキップは再読込後本人「スキップした」。同一ロード内で既スキップの章を再スキップしない既存 attemptedChapters_ は維持。第1期の対象特定ファイルの章末補完・第2期章挿入は未確認／未実施。元の固定10件は従来4件＋中央フォーカスの5/10、配信位置の選択成功1/1は別枠（前の記録では混算）。追加resume/keepは1/2、章2件は個別PASS未確定。
- 不具合：Introのマーカーが保持ルール設定後も橙色、保持判定 ChapterKeep.hpp がIntroに非対応。ライト外観の背景が暗色固定。右固定の【枠名】位置を隣接と統一する本人指示。初回R100候補では配置変更時に全角gapへ戻す処理が残っていたため修正。本人「よしやれ あとこんかいでチェックした普段使う項目はデフォでONにしておけ」。
- R100 branch r100-profile-alignment commit 8ea5f6d21509f7567b74ff7e123e0a04659e6906、R99から5ファイルのみ変更（PlaylistDock.cpp, ChapterKeep.hpp, SettingsStore.hpp/.cpp, test_dock_behavior.cpp）。共通5論理px、隣接側追加6px・右固定0維持、外観dark #363C46維持／light #CBCBCB（メイン比較画像の背景の代表RGB 203,203,203に合わせた指定値）・停止時透明維持、テーマ変更即時反映。Intro/番号付きIntroをOP、Outro/番号付きOutroをEDとして保持判定のみ拡張。スキップと橙マーカーは既存共通判定を使用。既定ON: sceneResume, chapterMarkersEnabled, chapterAutoSkip、既定キーワードに今回使用したintro追加。明示保存済み設定・キーワードを上書きしない。部分一致・動画プレビュー・自動シーン切替は既定OFF維持、個別保持ルールは空、重複防止ON維持、中央フォーカスは従来自動。OBS native設定の変更なし。レジュームはnative2項目がOFFの場合のみ対応、既存手動変更ロジックを変更しない。
- 変更の3個のdoctestケース本体をC++17で独立実行、g++ -Wall -Wextra -Werror、43 assertions PASS（章保持19、残り静的な配置・テーマ・既定値検査）。Qt/OBSの実機・全suite未実施。5変更ファイルコミットから再取得して作業内容と完全一致、R99比較差分5ファイル限定。手動workflow .github/workflows/r100-profile-alignment-windows.yml main 26c9180104ce5881c3abda121971a53194f88566、製品SHA再取得照合、workflow_dispatchのみ、未起動。R100修正4件（枠名、保持、背景、初期値）実機0/4。R99復元資産は維持。
- 次：本人がGitHub Actionsの Playlist Deck R100 Profile Alignment Windows をmainで手動Run workflow。実際のrun/ジョブ成功・全テスト・Artifactと外側/内側/両DLL SHA照合後にZIP提供。メインRYZEN3900の停止済み予備C:\OBS_SubBackupのみR99成功コマンドを当該R100ハッシュで更新。確認対象は両モード枠名位置、Intro保持（対象パス一致→橙解除→スキップしない、同じ章を一度スキップ済みの場合は別ファイルから戻す）、ライト/ダークの背景、未設定時のONおよび設定保存。通常復帰・手動選択は既存成功結果を維持。正式昇格・本番配布は未実施。追加開発なし。

## R100手動ビルド保留・独立最小化の追加相談（2026/12/27 20:59 JST）
本人「まった」：OBS本体最小化時にも浮動Deckを表示し続けたい、Deck自身の独立最小化ボタンも欲しいとの相談。R100の手動run案内を保留。現行setupFloatingAppearanceはOBS所有QDockWidgetのカスタムタイトルバー（透過スライダー、×）のみ、浮動/ドック切替・位置/透過/スナップを維持。Windowsのowner最小化に伴うowned window非表示は公式仕様。独立表示は浮動Deck限定でnative ownership/Qtの状態管理・タスクバー復帰・OBS終了/ドック復帰・複数OBS識別・既存操作を保護する必要がある。hideEventは自動skip有効時のみuiTimer継続、onTickは不可視でスケジュール等の一部処理を省略するため、単純なhideやcloseへの置換は不可。具体的な方法と復帰UIを決め、実装範囲承認後に候補化する。今回はソース調査のみ、R100コード変更・ビルド・実機操作なし。

## R100独立最小化・タイトル光学整列・透過右クリック統合候補（2026/12/27 21:16 JST）
本人承認「じゃあそれで」＋透過スライダーは右クリックへ移す、×/最小化の大きさ・中心線・既存デザイン親和性・既存上下ズレ確認。前R100候補 8ea5f6d21509f7567b74ff7e123e0a04659e6906 未ビルドからの追加、成功R99を保護。branch r100-profile-alignment product 615373a3326b119fc952c050cdbad95fdee8c9eb、workflow .github/workflows/r100-profile-alignment-windows.yml main 67e200826ad1aee9faabc02b020ea9ebe2a1ba09。同workflowの製品SHAのみ更新・workflow_dispatchのみ・未起動。前候補はビルド対象から除外。
- 本人添付 image(2).png（297×23px、Library libfile_270fe8bc44b48191ab1aed4d748c7626）の暗色画素(max RGB<145)を読み取り、明背景との差に基づく重心y（画像上device px）title 11.72、profile 10.49、dot 12.44、status 10.53。丸が状態文字より約1.9px下、英字title約1.2px下。枠名と状態文字はほぼ一致。画像は部分切り抜きで画面上の絶対位置・DPIは新規実測していない。title内容領域を上1論理px、Profile/状態/両ボタンを中央揃え、丸をfont記号の実描画から半径3.2論理pxのDPI対応円＋状態文字ink bounds中央に変更。成功色・点滅・タイトル高32・既存枠・隣接/右固定の余白を維持。両caption 28×28論理px、記号12論理px/1.6論理px線幅、実中心QRectF(rect()).center()、通常透明・明暗配色追従・closeのみ赤hover、最小化控えめhover、focus表示。実機の描画/実寸は未確認。
- 透過を既存プレイリスト右クリックの配信ステータス位置直後のsubmenuに移動、30–100/1刻み/5 page、現行値%表示、即時反映、submenu閉時に変更分保存・再訪時も保存。設定キーfloatingOpacity/背景のみ透過/不透明100の既存意味・Acriの青#569cffと既存6テーマ配色維持。タイトルから幅56のスライダー、22の旧×を除き28×2（列間隔同条件で22論理px余裕の設計値）。ドック状態は従来通り透過無効。
- 独立最小化はWindows浮動Deckに限定。既存QDockWidget QObject親/OBS登録・再ドック処理を保持し、QWindow transientParentと同一プロセスの当該top-level HWNDのnative ownerを解除、対象のWS_EX_APPWINDOWを設定/TOOLWINDOWのみ除去、その他のextended style保持。必要な初回native可視更新のみ、位置/寸法/FG強制変更なし。失敗時は元style/owner戻しとボタン無効、showMinimizedは適合確認後のみ。WA_QuitOnClose=false、×は従来dock closeのまま。既存Show/WinIdChange、topLevelChangedで再同期、単発キューの重複防止と再入防止、常時ポーリングなし。他OBS・別HWND操作なし。既存uiTimerは最小化時に継続、auto skipは既存判定で継続、非表示最小化時の予約発火も維持、通常close時の停止/OBS shutdown維持。タスクバー出現・復元/OBS本体の通常最小化・再ドック時のnative flags・OBS終了・複数OBSの動作は実機未確認。OBS tray最小化は今回の合格対象外。必要に応じR99への既存成功方式復元。
- 変更14ファイル（PlaylistDock.cpp/.hpp、tests/test_dock_behavior.cpp、10locale、tools/locales.json）を製品commitから再取得一致、比較差分14件限定。追加の2 source guardケース42 assertions、前R100の43と合わせ実ソースから抽出C++17 g++ -Wall -Wextra -Werror 85 assertions PASS（OP保持判定部分は実行、UI/Win32はソース確認のみ）。300キー×10locale集合一致・新3キー内容一致。Qt/Win32コンパイル、全既存CI、実機・長時間は未実施。R100全追加対象をコード実装済み・実機未確認。固定既存5/10維持、母数を追加で変更しない。
- 次：本人手動 GitHub Actions Playlist Deck R100 Profile Alignment Windows / main。既存35分上限、並列2、全suite、パッケージ照合維持。成功Artifactの外/内ZIP/DLL SHA確認とLibrary保存、RYZEN3900停止済みC:\\OBS_SubBackupのみハッシュ照合更新コマンド提供。本番・設定・動画・稼働OBSは変更しない。実機確認：タイトル全体スクショ・両配置・ライト/ダーク・×/−の中心/サイズ・配信状態丸/文章、透過右クリ（値/保存/範囲）、メインOBS通常最小化してDeck残存→Deckのみ最小化→タスクバー復帰→OBS復帰→浮動/ドック戻し・×で再表示・通常終了、再生/auto skip/予約/レジューム維持。すでに成功した通常機能の一律反復不要、独立最小化が影響する範囲のみ確認。正式昇格なし。

## R100 Windows成功・更新用ZIP提供（2026/12/27 21:23 JST）
本人手動run 52107369540 / job 161122172644 success。workflow main 67e200826ad1aee9faabc02b020ea9ebe2a1ba09 / 製品固定 615373a3326b119fc952c050cdbad95fdee8c9eb。全既存core試験、再生回帰、編集ガード、全suite、OBS依存、Windowsプラグイン本体ビルド、package・hash検証・Artifact upload成功。Artifact 17975024825、2027/01/03 21:21 JST期限。PlaylistDeck-R100-ProfileAlignment-Windows.zip 829057 bytes、外側SHA256 17738EAFA497F12DBD8FA4E417C9CA8757E6D907AE807CF59B9D1AB2883F468C（GitHub digest一致）、内側830355 bytes SHA 5F7B57A3D7C95358E0465D63D6B39F895E7EED2B4A9DD9E8BA20A9EA367C9706（SHA256.txt一致）、両DLL 938496 bytes SHA D4A6B4C22D76010B6834FA1B5D3326FF5F61AD43B6468587426E4C27587C4E2C 一致、外/内CRC正常、全10locale新3キーとR96既存設定キー確認。Library libfile_afa7b3b9942081919cd1de01dcee8172 保存成功、ローカルidentity/サイズ/ハッシュ確認済み。R100未実機・未配置・正式昇格なし、既存10項目5/10維持。R99予備、本番、動画、設定保護。
次：RYZEN3900のD:\\Downloadsに同ZIP保存、停止済みC:\\OBS_SubBackup (R99 DLL ED235DA52D7D09496CE02BD25B569CE9DCD01F7BC08873837652A5B56AF70DC9)のみ更新。R99成功コマンドの版名・検証済みhash変更。以下未実行。配信録画中本番は触らない、更新後は指定検証OBSのみ起動・実機確認へ。
```powershell
$ErrorActionPreference='Stop'; if($env:COMPUTERNAME -ne 'RYZEN3900'){throw 'Wrong PC'}; $r='C:\OBS_SubBackup'; $z='D:\Downloads\PlaylistDeck-R100-ProfileAlignment-Windows.zip'; $d='obs-plugins\64bit\obs-playlist-deck.dll'; $dh='D4A6B4C22D76010B6834FA1B5D3326FF5F61AD43B6468587426E4C27587C4E2C'; function CheckStopped{if(@(Get-CimInstance Win32_Process -Filter "Name='obs64.exe'" | Where-Object {!$_.ExecutablePath -or $_.ExecutablePath -like "$r\*"}).Count){throw 'TEST OBS RUNNING OR PATH UNKNOWN'}}; CheckStopped; if((Get-FileHash -LiteralPath $z).Hash -ne '17738EAFA497F12DBD8FA4E417C9CA8757E6D907AE807CF59B9D1AB2883F468C'){throw 'ZIP SHA256 mismatch'}; if((Get-FileHash -LiteralPath "$r\$d").Hash -ne 'ED235DA52D7D09496CE02BD25B569CE9DCD01F7BC08873837652A5B56AF70DC9'){throw 'Existing R99 DLL mismatch'}; $t=Join-Path 'D:\DevWork\Temp' ('R100_'+[guid]::NewGuid().ToString('N')); $b=Join-Path 'D:\DevWork\Archive' ('BeforeR100_'+(Get-Date -Format yyyyMMdd_HHmmssfff)); try{New-Item -ItemType Directory -Path $t -Force | Out-Null; Expand-Archive -LiteralPath $z -DestinationPath "$t\outer"; $i="$t\outer\obs-playlist-deck-windows.zip"; if((Get-FileHash -LiteralPath $i).Hash -ne '5F7B57A3D7C95358E0465D63D6B39F895E7EED2B4A9DD9E8BA20A9EA367C9706'){throw 'Inner ZIP mismatch'}; Expand-Archive -LiteralPath $i -DestinationPath "$t\inner"; $p="$t\inner\obs-playlist-deck"; if((Get-FileHash -LiteralPath "$p\obs-playlist-deck.dll").Hash -ne $dh -or (Get-FileHash -LiteralPath "$p\bin\64bit\obs-playlist-deck.dll").Hash -ne $dh){throw 'DLL mismatch'}; $files=@([pscustomobject]@{Source="$p\obs-playlist-deck.dll";Relative=$d})+@(Get-ChildItem -LiteralPath "$p\data\locale" -File -Filter '*.ini' | ForEach-Object {[pscustomobject]@{Source=$_.FullName;Relative="data\obs-plugins\obs-playlist-deck\locale\$($_.Name)"}}); if($files.Count -ne 11){throw 'Package count mismatch'}; foreach($f in $files){$q=Join-Path $r $f.Relative; if(!(Test-Path -LiteralPath $q -PathType Leaf)){throw "Existing file missing: $q"}; $v=Join-Path $b $f.Relative; New-Item -ItemType Directory -Path (Split-Path $v) -Force | Out-Null; Copy-Item -LiteralPath $q -Destination $v -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Backup verification failed'}}; CheckStopped; $changed=@(); try{foreach($f in $files){$q=Join-Path $r $f.Relative; $changed+=@($f); Copy-Item -LiteralPath $f.Source -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $f.Source).Hash){throw 'Verification failed'}}; Write-Host "R100 UPDATE SUCCESS: $r; DLL SHA256: $dh; BACKUP: $b" -ForegroundColor Green}catch{foreach($f in $changed){$q=Join-Path $r $f.Relative; $v=Join-Path $b $f.Relative; Copy-Item -LiteralPath $v -Destination $q -Force; if((Get-FileHash -LiteralPath $q).Hash -ne (Get-FileHash -LiteralPath $v).Hash){throw 'Restore verification failed'}}; throw}}finally{if(Test-Path -LiteralPath $t){Remove-Item -LiteralPath $t -Recurse -Force}}
```

## R101 ライトテーマ再生中コントラスト修正候補（2026/12/27 21:32 JST）
本人提示のライト外観画像（再生中帯の青文字が見づらい）に対し、提案の色調整とリストの現在ファイルの青を統一する了承「それで直してくれ」。R100 Windows成功・未実機候補 615373a3326b119fc952c050cdbad95fdee8c9eb を維持して追加。R101 branch r101-light-playback-contrast commit a7112f5ce69cff206acecbe88477484107e2a2fc、R100比較2ファイルのみ（PlaylistDock.cpp、test_dock_behavior.cpp）。live hostの既存6外観判定を使用しライト側再生中帯#DCE3E8・再生状態文字/アイコン/ファイル名/リスト現在行#24558C。ダークは既存帯#363C46・既存accent、停止時透明、検索一致色・欠損警告・シークバー・その他UI・フォント/サイズ/余白/スクロール/再生処理/設定・R100の全追加を維持。指定2色の相対輝度コントラスト5.88:1（実機測定ではない）。R100のテーマ切替経路を維持、変更2ファイルのローカルgit blob hashとコミット結果一致。実際の2 source guardケースを抽出してg++ C++17 -Wall -Wextra -Werrorで21 assertions PASS（静的検査）。Qt/Windowsビルド及び実機未確認。既存10件5/10維持、今回の追加実機0/1。
手動workflow .github/workflows/r101-light-playback-contrast-windows.yml main a96c904b857bd5a7b843da5b8a3b960942d853a0、R100成功手順・上限を維持、コード固定SHAだけ差替と名称変更、再取得一致。未起動。次は本人が Playlist Deck R101 Light Playback Contrast Windows をmainでRun workflow、成功Artifact照合・ZIP保存/提供、R99またはR100の実際の検証OBS DLLを確認し停止済C:\\OBS_SubBackupだけ更新。R100未適用ならR101へ直接更新してよい（R100変更全部含む）。現行R99検証履歴、本番、既存ファイル、R100成功ビルド資産は保護。R101色とR100前記未確認項目を実機確認。正式昇格なし。
