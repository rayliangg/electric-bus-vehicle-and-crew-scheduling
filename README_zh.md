# 電動公車車輛排程與司機排班

[English](README.md) | 中文

1. [要解決的問題](#要解決的問題)
2. [青島題組資料集](#青島題組資料集)
3. [演算法與修改](#演算法與修改)
4. [建立執行環境](#建立執行環境)
5. [執行排車與排司機](#執行排車與排司機)
6. [結果網頁](#結果網頁)
7. [檔案結構](#檔案結構)
8. [Licenses](#licenses)

## 要解決的問題

公車規劃通常分五步，這裡只做最後兩步（Ceder & Wilson, 1986）：

| 步驟 | 決定什麼 | 有沒有做 |
|---|---|---|
| 1. 路網設計 | 有哪些路線、每條路線停哪些站 | 沒有，用資料給的路線 |
| 2. 班距設定 | 每條路線多久發一班 | 沒有 |
| 3. 時刻表 | 每一班幾點發車、幾點到站 | 沒有，資料直接給班次 |
| 4. 排車 | 每台車依序跑哪些班次、什麼時候充電 | 有 |
| 5. 排司機 | 每位司機一天做哪些工作段 | 有 |

給一天的公車班次，先排車，再排司機。

- 排車：每班一台車，電量不低於下限。車越少越好，其次空車里程越短越好。
- 排司機：把每台車的一天切成幾段，每段一位司機，符合工時和休息規定，成本越低越好。

車和司機都可以選擇跨路線或只跑一條路線。

## 青島題組資料集

資料集來自 [GitHub](https://github.com/Andygqun/A-genetic-algorithm-with-trip-adjustment-strategy-for-multi-depot-electric-bus-vehicle-scheduling-pr)，是青島 5 條公車路線（4、59、60、803、k1）一天的真實時刻表，原始檔在 `data/qingdao/extracted/`，沒有改過：

- `Timetables of the 7 problem instances.xlsx`：7 題的時刻表。
- `Parameters of the 7 problem instances.docx`：路線和車廠資訊，以及端點站之間、車廠到端點站的空車距離。

分成四個等級，數字大約是一天的班次數：

| 等級 | 班次 | 路線 |
|---|---|---|
| 100 | 106 | 59 |
| 200 | 224 | 4 |
| 400 | 452 | 4、59、60 |
| 800 | 782 | 4、59、60、803、k1 |

## 演算法與修改

- **排車**：[ElectricalVSP-ColumnGeneration](https://github.com/axelparmentier/ElectricalVSP-ColumnGeneration)，列生成加潛水法。
  - 原本要用付費的 CPLEX，換成免費的 HiGHS，原始碼沒改。做法是寫了一個和 CPLEX 同名的標頭檔 `parmentier_highs/highs_shim/ilcplex/ilocplex.h`，提供原版用到的 CPLEX 類別（`IloModel`、`IloCplex` 等），實際求解交給 HiGHS。編譯時原版 include 到的是這個檔案，所以不用裝 CPLEX。
  - 每台車只跑一條路線時，每條路線分開同時排，再合起來（[pipeline/vehicle.py](pipeline/vehicle.py#L74-L85)）。
- **排司機**：[BDSP](https://github.com/NGSSistemas/BDSP)，建構法加禁忌搜尋。
  - 原版 Python 改寫成 C++（`ngs_cpp/`），結果相同，單核快數百倍。編譯後可以這樣比對兩版，全部相同會印出 `ALL SAME`：

    ```bash
    environment/venv/bin/python ngs_cpp/test/compare.py
    ```

  - 每位司機只跑一條路線時，每條路線分開同時排，再合起來（[pipeline/driver.py](pipeline/driver.py#L47-L54)）。

## 建立執行環境

```bash
environment/setup.sh          # Python 環境和 HiGHS
parmentier_highs/build.sh     # 排車程式
ngs_cpp/build.sh              # 排司機程式
```

## 執行排車與排司機

後面接等級，不寫就四個都跑：

```bash
environment/venv/bin/python run.py 400 800                        # 都不限路線
environment/venv/bin/python run.py 400 800 --fixed-vehicle-route  # 車只跑一條路線
environment/venv/bin/python run.py 400 800 --fixed-driver-route   # 司機只跑一條路線
environment/venv/bin/python run.py --all-combinations             # 四個等級、四種組合全跑
```

結果在 `data/results/`。

## 結果網頁

線上版：[中文](https://rayliangg.github.io/electric-bus-vehicle-and-crew-scheduling/demo/index.html)、[English](https://rayliangg.github.io/electric-bus-vehicle-and-crew-scheduling/demo/index_en.html)。

也可以用瀏覽器打開專案裡的 [demo/index.html](demo/index.html)（中文）或 [demo/index_en.html](demo/index_en.html)（英文）。

- 選等級，再從四種路線規則點一種，選車和司機要不要只跑一條路線。每種都列出要幾台車、幾位司機、跑幾公里。100 和 200 只有一條路線，不用選。
- 看每台車跑哪些班次、每位司機開哪幾段。
- 滑鼠指到一格，兩張圖會一起標出同一台車或同一位司機。點一下標著不動，並列出班次或工作段，按 Esc 取消。也可以用方向鍵移動、Enter 固定。
- 點「超過 9 小時」（從出場到回場）或「連續超過 4 小時」（中間沒有 30 分鐘以上的空檔）的人數，會標出是哪些司機。

重跑 `run.py` 之後，執行這行更新網頁：

```bash
environment/venv/bin/python demo/build.py
```

## 檔案結構

```
├── run.py              主程式
├── pipeline/           排車、排司機
├── common/             讀資料、切工作段
├── environment/        建環境
├── data/               原始資料和結果
├── demo/               結果網頁（index.html 中文、index_en.html 英文）
├── parmentier_highs/   排車程式
└── ngs_cpp/            排司機程式
```

## Licenses

[ElectricalVSP-ColumnGeneration](parmentier_highs/LICENSE) (MIT), [HiGHS](https://highs.dev) (MIT), [BDSP](https://github.com/NGSSistemas/BDSP) by NGS Sistemas, and [Qingdao bus data](https://github.com/Andygqun/A-genetic-algorithm-with-trip-adjustment-strategy-for-multi-depot-electric-bus-vehicle-scheduling-pr).