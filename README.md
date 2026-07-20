# three-body

[![build](https://github.com/nanamitm/three-body/actions/workflows/build.yml/badge.svg)](https://github.com/nanamitm/three-body/actions/workflows/build.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

三体問題を中心に、重力多体系を数値積分して軌跡をリアルタイムに描画する Qt 6 / C++17 のデスクトップアプリケーション。

![スクリーンショット](docs/screenshot.png)

## 特徴

- **N 体対応** — 3 体の古典的な解に加えて、最大 200 体まで扱える。
- **3 種類の積分器** — シンプレクティック 2 種（Velocity Verlet / Yoshida 4 次）と RK4 を
  実行中に切り替えられる。
- **可変刻み幅** — 最接近距離・最大速度・最大加速度から安全な刻み幅を決め、
  1 フレーム分の時間をサブステップに分割する。近接遭遇でも破綻しにくい。
- **保存量の可視化** — 全エネルギー・角運動量と `|ΔE/E₀|` を常時表示。積分精度がその場で分かる。
- **5 種類のプリセット** — 有名な周期解からカオス的な散乱まで。
- **インタラクティブな表示** — ホイールで拡大縮小、ドラッグで平行移動、重心追従の切り替え。

## 物理

単位系は `G = 1` の無次元系。運動方程式は

```
d²rᵢ/dt² = Σ_{j≠i} m_j (r_j − r_i) / (|r_j − r_i|² + ε²)^{3/2}
```

`ε` は softening 長で、r → 0 での特異点を回避するために導入している。
初期状態は毎回、重心が原点・全運動量がゼロになるよう平行移動する。

### 積分器

| 積分器 | キー | 次数 | 性質 |
| --- | --- | --- | --- |
| Yoshida 4 次 | `yoshida4` | 4 | シンプレクティック。leapfrog を 3 段合成したもの。既定 |
| Velocity Verlet | `verlet` | 2 | シンプレクティック。1 ステップあたり加速度評価 1 回と最も軽い |
| ルンゲ＝クッタ 4 次 | `rk4` | 4 | 非シンプレクティック。1 ステップあたり加速度評価 4 回 |

シンプレクティック法は刻み幅が一定ならエネルギー誤差が蓄積せず有界に留まる。
そのため刻み幅は **ブロック単位**（16 ステップごと）でのみ見直し、ブロック内では一定に保っている。
毎ステップ変えると精度は上がるがシンプレクティック性が失われ、逆にフレーム単位で固定すると
フレームの途中で始まる急接近に追随できない。その中間を取った形。

参考値（ピタゴラス三体問題、t ≈ 22 まで積分したときの `|ΔE/E₀|`）:

| 積分器 | 誤差 |
| --- | --- |
| `rk4` | 1.3 × 10⁻⁵ |
| `yoshida4` | 3.0 × 10⁻⁵ |
| `verlet` | 3.9 × 10⁻³ |

この系は近接遭遇が支配的なので、短時間では次数の高い RK4 が有利に出る。
シンプレクティック法の利点は、長時間積分でも誤差が系統的に増えていかない点にある。

### プリセット

| プリセット | キー | 体数 | 内容 |
| --- | --- | --- | --- |
| 8 の字解 | `figure8` | 3 | Chenciner–Montgomery の周期解。等質量 3 体が 1 本の 8 の字を辿る |
| ラグランジュ正三角形 | `lagrange` | 3 | 正三角形を保ったまま重心を回る円軌道解 |
| ピタゴラス三体問題 | `pythagorean` | 3 | 質量 3:4:5 を直角三角形の頂点に静止配置。カオス的散乱の末に 1 体が放出される |
| 連星 + 第三天体 | `hierarchical` | 3 | 内側の連星と、それを遠方から周回する軽い天体（階層的三体系） |
| 中心星 + リング | `ring` | 可変 | 重い中心星の周りを多数の軽い天体が円軌道で回る |
| ランダム | `random` | 可変 | 乱数による初期条件 |

`ring` と `random` は「天体数」で 2〜200 体を指定できる。

## 操作

| 操作 | 動作 |
| --- | --- |
| ホイール | 拡大縮小 |
| ドラッグ | 平行移動 |
| ダブルクリック | 表示リセット |
| `Space` | 再生 / 一時停止 |
| `R` | リセット |

## コマンドラインオプション

```
three-body [--preset <name>] [--bodies <count>] [--integrator <name>]
```

```bash
three-body --preset ring --bodies 40
three-body -p pythagorean -i rk4
```

## ビルド

必要なもの: **Qt 6.5 以上**、**CMake 3.21 以上**、**Ninja**、C++17 対応コンパイラ。

### Windows（かんたん）

Qt のインストール先を自動検出してビルド・起動する:

```powershell
.\run.ps1
```

Qt の場所を明示する場合や Debug ビルド:

```powershell
.\run.ps1 -QtDir C:\Qt\6.11.1\msvc2022_64 -BuildType Debug
```

### CMake プリセット（全プラットフォーム共通）

Qt の場所を `CMAKE_PREFIX_PATH` で伝えてから:

```bash
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.1/gcc_64   # Windows なら $env:CMAKE_PREFIX_PATH="C:/Qt/6.11.1/mingw_64"
cmake --preset release
cmake --build --preset release
./build/release/three-body
```

`debug` プリセットも用意している。

### 配布用にまとめる

Qt のランタイム一式を同梱した形で出力する:

```bash
cmake --install build/release --prefix dist
```

## 構成

```
.
├── CMakeLists.txt          # ビルド定義（Qt6::Widgets / AUTOMOC / deploy）
├── CMakePresets.json       # release・debug プリセット
├── run.ps1                 # Windows 用のビルド & 起動スクリプト
├── src/
│   ├── main.cpp            # エントリポイント
│   ├── body.h              # 天体 1 個のデータ
│   ├── simulation.h/.cpp   # 重力計算・RK4 積分・プリセット・保存量
│   ├── simulationview.h/.cpp  # 描画（軌跡・グロー・スケールバー）とズーム／パン
│   └── mainwindow.h/.cpp   # UI とタイマー駆動のフレーム更新
└── .github/workflows/      # Windows / Linux のビルド CI
```

物理（`Simulation`）と描画（`SimulationView`）は分離してあり、`Simulation` は Qt の GUI に依存しない。

## ライセンス

[MIT](LICENSE)
