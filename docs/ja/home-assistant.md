<!-- translated from docs/home-assistant.md, sha256 abf774118960 -->
# Home Assistant と Boréale エージェント

PlayShelf は、していることを [Home Assistant](https://www.home-assistant.io/) に伝えられます。残りのダウンロード、進行中のダウンロード、SD カードの空き容量です。これは **Boréale エージェント** を通して行います。エージェントは本体のバックグラウンドで動く小さなプログラムで、すべての Boréale のホームブリュー（現在は PlayGuard と PlayShelf）のために、MQTT ブローカーへの接続を 1 本保ちます。各ホームブリューが自分の情報と命令を追加し、本体自身の情報はエージェントが自分で公開します。

MQTT ブローカー（Home Assistant の Mosquitto アドオンで十分です）、Home Assistant の [Boréale 統合](https://github.com/boreale-labs/boreale-ha)、本体の Atmosphère が必要です（エージェントは sysmodule です）。

## Home Assistant に表示されるもの

- **エージェントだけで**（ホームブリューを開いていなくても）：本体のハードウェア、電源、ネットワーク、ストレージ、オンラインかどうかと最後に確認された時刻、そして Boréale のホームブリューの通知。
- **PlayShelf があると**：*PlayShelf downloads left*、*PlayShelf download progress*、*PlayShelf last installed*、*PlayShelf SD card free space*、*PlayShelf downloading*、*PlayShelf download problem*、そしてボタン *Pause PlayShelf downloads*。PlayShelf を開いている間だけ表示され、閉じると利用不可になります。ボタンはキューを一時停止します。再開は本体で行います。
- **PlayGuard があると**：みまもり設定、プレイ時間、ゲーム、Home Assistant からの命令。PlayGuard 自身のドキュメントのとおりです。

## PlayShelf から設定する

1. **オプション › Home Assistant link**：*Connect to the broker* をオンにして、ブローカーのアドレスとポートを入力します。TLS を使うなら *Secure connection (TLS)*、そしてブローカーが求めるユーザーとパスワードも入力します。これらの設定は共有されます。PlayGuard とエージェントは同じファイル（`sd:/config/boreale/link.conf`）を読むので、設定は 1 回で済みます。
2. **オプション › Boréaleエージェント** を開き、もう一度 **Boréaleエージェント** を選んで、**インストール** を選びます。PlayShelf は同梱のエージェントのコピーを SD カードに置いて起動し、応答することを確認します。新しいものが応答しないときは、前のものに戻します。**本体と同時に起動** にしておくと、再起動後も動き続けます。
3. Home Assistant で Boréale 統合を追加します。本体はブローカー上で自動的に見つかります。

同じページには、より新しいエージェントが公開されているときは **更新**、さらに **今すぐ停止** または **今すぐ開始**、**前のバージョンに戻す**、**削除** も表示されます。停止やアップデートでは、エージェントはブローカーから正常に切断するので、Home Assistant はタイムアウトを待たずに、本体がオフラインになったことがわかります。

## エージェントのバージョン

エージェントには、PlayShelf とは別のバージョン番号があります。1つ前の画面の **今すぐ確認** と **毎日確認する** は、GitHub でエージェントのリリースを確認します。勝手にインストールされることはありません。PlayShelf は、通信できるエージェントだけを提示します。**バージョンと互換性** には最近のバージョンが並び、先に PlayShelf を更新する必要があるときはそう表示されます。

PlayShelf の開発ビルドに同梱のエージェントは、リリースではなくコミットから作られていることがあります。その場合は `main` とそのコミットで表示されます。自動では更新されません。より新しいリリースが公開されたら、**リリースに戻す** でインストールできます。

## PlayShelf の状態を公開する

*オプション › PlayShelfの状態を公開（Boréaleエージェント）* は、PlayShelf がエージェントと通信するかどうかを決めます。オフにすると何も送りません。ダウンロード、空き容量、ボタンはなくなり、それらのエンティティは利用不可になります。エージェントとほかのホームブリューには影響しません。

## 知っておくこと

- エージェントと PlayShelf が公開するものは、*自分の* ブローカーにだけ送られます。
- ブローカーのパスワードは、ほかのホームブリューの設定と同じく、SD カードの `link.conf` に平文で保存されます。この本体のトピックだけにアクセスできるユーザーを使い、ブローカーが対応しているなら TLS を使ってください。
- エージェントは PlayShelf または PlayGuard が、先に使ったほうでインストールします。どちらも同じ 1 つのエージェントを管理します。
