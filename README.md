# CH552 IRリモコン rev.1

日本語 | [English](./README_en.md)


![IR Remote](assets/ch552_ir_remote_1.jpg)

CH552G と MX スイッチで作る、電池駆動の赤外線リモコンです。キーを押すとスリープから復帰し、NEC 形式の 38 kHz 赤外線信号を送信します。

アルカリ乾電池（単4形または単5形）2 本で動作し、**乾電池動作時は低消費電流**になるよう設計しています。CH552G の次の機能を使い、待機時の消費電流はチップ単体では約 4 µA まで下がります。

- **Deep sleep とキー入力によるウェイクアップ**: 待機中は `PCON` レジスタの `PD` ビットでスリープし、P1.4 (`SW_STATE`) が LOW になると復帰します。
- **内部 3.3 V LDO の停止**: 電池動作時は 3.3 V を外付け昇圧コンバーターが供給するため、`GLOBAL_CFG` レジスタの `bLDO3V3_OFF` ビットで内部 LDO を停止します。
- **未使用機能の停止**: ADC とアナログコンパレーターを無効にし、未接続の I/O は出力 LOW に固定します。

USB Type-C 接続時はスリープしない常時動作となり、USB 経由でのファームウェアの書き込みや、キー入力と送信コマンドのデバッグ出力ができます。

## 目次

- [リポジトリ構成](#リポジトリ構成)
- [ハードウェア](#ハードウェア)
- [PCB と組み立て](#pcb-と組み立て)
- [ファームウェア](#ファームウェア)
- [ビルドと書き込み](#ビルドと書き込み)
- [発展性](#発展性)
- [ライセンス](#ライセンス)

## リポジトリ構成

| 内容 | パス |
| --- | --- |
| 回路図 | [`ch552_ir_rc_rev1.kicad_sch`](./ch552_ir_rc_rev1.kicad_sch) |
| PCB | [`ch552_ir_rc_rev1.kicad_pcb`](./ch552_ir_rc_rev1.kicad_pcb) |
| KiCad プロジェクト | [`ch552_ir_rc_rev1.kicad_pro`](./ch552_ir_rc_rev1.kicad_pro) |
| スケッチ | [`ch552_ir_rc1/ch552_ir_rc1.ino`](./ch552_ir_rc1/ch552_ir_rc1.ino) |
| 独自のシンボル・フットプリント | [`lib/`](./lib/) |

## ハードウェア

### 回路の構成

| 部分 | 部品 | 役割 |
| --- | --- | --- |
| マイコン | CH552G（SOP-16） | キー入力、赤外線信号生成、USB CDC |
| 電源切替 | スライドスイッチ IS-2235（SW1） | 電源の切り替え（ON = 乾電池側、OFF = USB 接続側） |
| 昇圧 | AE-XCL103-3V3（U2） | 電池電圧から 3.3 V を生成 |
| 赤外線送信 | IRLED （LED1かLED2のいずれかに装着）、2SC1815（Q1） | CH552G の P1.7 でトランジスターを駆動 |
| キー | MX スイッチ ×5（SW10～SW14） | 操作入力 |
| ウェイクアップ | BAT54TW ×2（U3, U4）、R9 1 kΩ、C3 1 µF | 全キーをダイオード OR で結合し、押下時に `SW_STATE` を LOW にする。R9 と C3 は `SW_STATE` の RC フィルター |
| USB | USB Type-C（J1）、CC 用 5.1 kΩ ×2 | 給電、ファームウェア書き込み、デバッグ用 |
| 補助 | 動作表示 LED（LED3、R8 330 Ω）、BOOT1 / RST1 ヘッダー | 動作確認、書き込み時の操作 |

![回路図](./assets/ch552_ir_rc_rev1_sch.png)

*図 1　回路図*

### 電源

- スイッチを **ON（乾電池側、VBAT）** にすると乾電池で動作します。VSRC は外付け抵抗で LOW に保たれ、スケッチは電池動作と判断します。
- **USB 接続時は、スイッチを OFF（USB 接続側）にします。** VSRC が HIGH になり、スケッチが USB 動作を検出して USB CDC を有効にします。
- SW1 は 2 回路を同時に切り替えます。電池側では CH552G の VCC と 3.3 V 端子（`3V3`）に昇圧コンバーターの出力（`V33`）を接続し、USB 側では VCC に `VBUS`（+5 V）、`3V3` 端子に VSRC を接続します（CH552G 内部の 3.3 V レギュレーター出力が VSRC に現れ、P3.3 が HIGH になります）。
- 赤外線 LED の電源（CH552G の VCC と同じ）は USB 時が +5 V、電池時が +3.3 V です。LED の直列抵抗は +3.3 V を前提に選んでいます。
- **VBAT 動作時は、CH552G 内部の 3.3 V レギュレーターは不要です。** 3.3 V は昇圧コンバーター（下記）が供給するため、スケッチが起動時に内部レギュレーターを停止します。なお、内部レギュレーターが流せる電流は 30 mA 程度です。

#### 昇圧コンバーター AE-XCL103-3V3

VBAT 動作時の 3.3 V は、秋月電子通商の昇圧型 DC-DC コンバーター [AE-XCL103-3V3](https://akizukidenshi.com/catalog/g/g116116/)（TOREX 製 XCL103 使用、3.3 V 出力）から供給します。入出力のコンデンサを実装済みで、IN、GND、OUT を配線するだけで使えます。次の利点があります。

- **乾電池が消耗しても 3.3 V を維持**: 起動には 0.9 V が必要ですが、起動後は IC の動作保持電圧である 0.65 V まで 3.3 V を出力し続けます。乾電池 2 本の電圧が 1.0 V 以下に下がっても動作し、電池をほぼ使い切れます（動作保持電圧は [XCL102/XCL103 のデータシート](https://akizukidenshi.com/goodsaffix/XCL102-103-j.pdf)による）。
- **電池電圧によらず一定の電圧**: 新品の電池から消耗した電池まで、CH552G と赤外線 LED ドライバーに同じ 3.3 V を供給できます。
- **軽負荷でも高効率**: PWM/PFM 自動切替制御（XCL103）により、キーを押していない待機時のような軽負荷から、赤外線送信時の重負荷まで効率よく動作します。
- **必要な電流を確保**: モジュールの仕様（実測値）では、出力電流は入力 0.9 V のとき 100 mA、1.5 V のとき 250 mA です。
- **部品点数が少ない**: 昇圧回路に必要なコイルとコンデンサがモジュールに実装済みで、昇圧回路用の外付け部品は不要です。

入力電圧の上限は 3.3 V です。アルカリ乾電池 2 本（新品で約 3.2 V）はこの範囲に収まります。

### ピン割り当て

スケッチの Arduino ピン番号は、CH55xduino の規則で `P1.7` → `17`、`P3.2` → `32` のように、ポート番号とビット番号を並べた値です。

| 信号 | ポート | ピン番号 | 説明 |
| --- | --- | ---: | --- |
| IR_OUT | P1.7 | 17 | 赤外線ドライバー出力 |
| SW_STATE | P1.4 | 14 | 全キーの OR。LOW でスリープ復帰、いずれかがオンを示す |
| VSRC | P3.3 | 33 |電源種別取得 HIGH = USB、LOW = 電池 |
| LED_INDICATOR | P3.0 | 30 | 動作表示 LED |
| SW10 | P3.2 | 32 | 赤外線コマンド `0xc1`（弱） |
| SW11 | P1.5 | 15 | 赤外線コマンド `0xa1`（中） |
| SW12 | P1.6 | 16 | 赤外線コマンド `0x81`（強） |
| SW13 | P1.1 | 11 | 押下は検出するが赤外線は送信しない（USB 接続時は「no IR command」を出力） |
| SW14 | P3.1 | 31 | 赤外線コマンド `0x0d`（停止） |

キーは内部プルアップで、押下時に LOW になります。P3.4（ピン番号 34）は未接続で、出力 LOW に固定します。

## PCB と組み立て

- 基板 1 枚だけで構成し、スイッチプレートは使いません。
- 表面に MX スイッチ（SW10～SW13 は 1.00 U、SW14 は 1.50 U のフットプリント）、動作表示 LED（LED3）、BOOT1 / RST1 ヘッダーを実装します。
- 裏面に CH552G、USB コネクター、電源（SW1、昇圧コンバーター、電池コネクター）、赤外線 LED とドライバーなどを実装します。
- 基板は筐体にねじ留めし、乾電池ケースはケース内または外部ケースに取り付けます。

KiCad で独自のシンボルやフットプリントが見つからない場合は、[`lib/`](./lib/) をライブラリーとして登録してください。

## PCB の外観

![PCB B面](./assets/ch552_ir_rc_rev1_pcb1.png)

*図 2　PCB B 面（裏面）*

![PCB F面](./assets/ch552_ir_rc_rev1_pcb2.png)

*図 3　PCB F 面（表面）*



## ファームウェア

[`ch552_ir_rc1.ino`](./ch552_ir_rc1/ch552_ir_rc1.ino) は CH55xduino 用のスケッチです。

- **送信形式**: NEC 形式（38 kHz キャリア、単位時間 560 µs）で、カスタムコード `0x3a`、コマンド、コマンドの反転値を送ります。
- **キー入力**: チャタリング対策として、5 ms 間隔で連続 5 回の LOW を確認して押下と判定します。SW13 は押下を検出しますが送信はしません。
- **電池動作**: 送信後、キーが離されるのを待って deep sleep に入ります。起動時に内部 3.3 V LDO を停止します。
- **USB 動作**: スリープせず、USB CDC にキー番号と送信コマンドを出力します。
- **クロック**: 12 MHz（内部発振）。キャリアの待ち時間は 12、16、24 MHz に対応しています。

## ビルドと書き込み

### 必要なもの

- Arduino CLI (1.6.0) 
- Visual Studio Code と Arduino for Visual Studio Code 0.8.0を利用。arduino-cliが動けばなんでもいい。 
- CH55xduino ボードパッケージ (0.26)
- Windows での「Bash ラッパーエラー」を回避するため、Git for Windowsを利用 (後述)。

ボードパッケージは、Arduino IDE のボードマネージャーの追加 URL に次を登録してインストールします。

```text
https://raw.githubusercontent.com/DeqingSun/ch55xduino/ch55xduino/package_ch55xduino_mcs51_index.json
```

### ボード設定
下図のようにします。

![Arduino IDE のボード設定](./assets/arduino_board_config.png)

*図 4　Arduino IDE のボード設定*

### Arduino CLI でのビルド

リポジトリーのルートで実行します。

```powershell
$fqbn = "CH55xDuino:mcs51:ch552:clock=12internal,usb_settings=usbcdc,upload_method=usb,bootloader_pin=p36"

arduino-cli compile --fqbn $fqbn --output-dir ch552_ir_rc1/build ch552_ir_rc1
arduino-cli upload  --fqbn $fqbn --port COM4 ch552_ir_rc1
```

ビルド成果物は --output-dir で指定される `ch552_ir_rc1/build/` に出力されます。

VSCodeを使う場合、コマンドパレット内の `Arduino: Verify` を選択することで同じコマンドラインが実行されます。

### Windows での Bash ラッパーエラー

Arduino CLI 1.5 以降と CH55xduino 0.0.26 の組み合わせでは、SDCC ラッパー（`sdcc.sh`）が Bash の配列構文を使うため、標準の BusyBox `ash` では次のエラーでビルドに失敗することがあります。

```text
syntax error: unexpected "(" (expecting "fi")
```

Git for Windows の Bash を使うように、次のファイルを作成します。

```text
C:\Users\<ユーザー名>\AppData\Local\Arduino15\packages\CH55xDuino\hardware\mcs51\<バージョン>\platform.local.txt
```

```text
compiler.wrapper.path.windows=C:/Program Files/Git/bin/bash.exe" "{runtime.tools.MCS51Tools.path}/wrapper
```

ビルドログのコマンドが `bash.exe .../wrapper/sdcc.sh` で始まっていれば有効です。Git を別の場所にインストールしている場合は、`bash.exe` のパスを読み替えてください。`platform.txt` を直接編集すると、パッケージ更新時に上書きされるため、`platform.local.txt` を使います。

## 発展性

現在のスケッチは特定の機器向けに、キーごとのコマンドを固定で送る構成です。ハードウェアは 5 キーと赤外線 LED 出力を備えているため、ファームウェアの変更だけで汎用の赤外線リモコンに発展させられます。

- **送出コードのテーブル化**: キーごとのカスタムコードとコマンドを、構造体の配列などのテーブルにまとめます。現在はカスタムコード `0x3a` を [`send_command()`](./ch552_ir_rc1/ch552_ir_rc1.ino) に直接書き、コマンドを `command_data[]` に持っています。カスタムコードもテーブルに含めれば、キーごとに別の機器を操作できます。
- **チェックデジットの計算**: 現在はコマンドの反転値だけを付加しています。送出コードから、機器の形式に応じたチェックデジット（チェックサムなど）を計算して付加すれば、コードを 1 つ書くだけで送信フレームを作れます。
- **他の形式への対応**: 送信部を NEC 形式の固定処理から分離すれば、他の形式にも対応できます。

![IR Remote](assets/ch552_ir_remote_2.jpg)


## ライセンス

| 対象 | ライセンス |
| --- | --- |
| ハードウェア設計（`lib/` を除く） | [CERN-OHL-P-2.0](https://ohwr.org/cern_ohl_p_v2.txt) |
| ファームウェアなどのソフトウェア | MIT |
| [`lib/`](./lib/) | [`lib/LICENSES.txt`](./lib/LICENSES.txt) を参照 |

詳細は [`LICENSE`](./LICENSE) を参照してください。サードパーティーの資料（データシートなど）は、それぞれのライセンスに従います。
