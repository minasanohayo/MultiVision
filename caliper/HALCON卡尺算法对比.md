# 卡尺模块（OpenCV 实现）与 HALCON 卡尺/拟合算法对比

> 对比对象：本项目的 `caliper/Caliper.cpp`（`LineCaliper` / `CircleCaliper`，OpenCV 实现）
> 参考版本：本机安装的 HALCON 24.11.1.0（`C:\Program Files\MVTec\HALCON-24.11-Progress-Steady`）
> 文档来源：`doc\html\reference\operators\*.html` 官方算子参考

---

## 1. 本项目卡尺模块的算法流程（现状）

### 1.1 线卡尺 `LineCaliper::run`（Caliper.cpp:359）
1. 由用户画出的线段 `start→end` 计算长度、角度与**法线方向**（`angle + 90°`）；
2. 沿线段等间隔布置 `num_calipers` 个卡尺（`t = i/(N+1)`，避开端点）；
3. 每个卡尺调用 `detectSingleEdge`：
   - `extractRotatedRoiOptimized`：`warpAffine`（INTER_LINEAR + BORDER_REPLICATE）抠出 `side_width × search_len` 的旋转矩形 ROI；
   - `cv::reduce` 按行平均投影成一维灰度剖面（对应 HALCON 的 "slices" 平均）；
   - `GaussianBlur(1×5)` 平滑；
   - 一阶差分得到梯度，按极性（正/负/双向）取**绝对值最大且超阈值**的一条边；
   - 边缘位置 = `edge_idx + 0.5 - search_len/2` 映射回原图坐标（**像素级量化**，无亚像素插值）；
4. 所有边缘点做 **RANSAC 直线拟合**（随机 2 点采样，内点阈值 2px，迭代 100 次），内点再用 `cv::fitLine(DIST_L2)` 最小二乘精化，投影出端点。

### 1.2 圆卡尺 `CircleCaliper::run`（Caliper.cpp:164）
1. 以先验圆心/半径为基准，在圆周上等角度布置 `num_calipers` 个卡尺；
2. 每个卡尺沿**径向**（圆心→圆周方向）搜索边缘，流程同 `detectSingleEdge`；
3. 边缘点做 **RANSAC 圆拟合**（随机 3 点，用 Kasa 代数最小二乘 SVD 解初值，内点阈值 2px，迭代 200 次），内点再用 `fitCircleKasa` 精化。

**本质**：这是"一维剖面边缘检测 + 鲁棒几何拟合"的经典卡尺范式，与 HALCON 的 1D Measuring / 2D Metrology 思路一致，但在**亚像素精度、平滑/梯度模型、鲁棒拟合算法、多实例支持**等环节有差距（见第 4 节）。

---

## 2. HALCON 中与"卡尺"对应的算子族

HALCON 里没有单独一个叫 "caliper" 的算子，卡尺能力由三族算子提供，按适用场景划分：

### 2.1 一维测量（1D Measuring）—— 最直接的"单条卡尺"对应
| 算子 | 作用 |
|---|---|
| `gen_measure_rectangle2` | 创建矩形测量对象（行、列、角度φ、半长 Length1、半宽 Length2、插值方式）。**预计算采样网格，可反复测量** |
| `gen_measure_arc` | 创建圆弧/环带测量对象（用于环形卡尺） |
| `measure_pos` | 沿矩形主轴方向提取 1D 剖面 → 高斯导数卷积 → 亚像素边缘定位，输出边缘点/幅值/间距 |
| `measure_pairs` | 同上，但把边缘**配成对**（亮-暗-亮 或 暗-亮-暗），直接输出 `IntraDistance`（边对间距=宽度）与 `InterDistance`（边对间隔=间隙） |
| `fuzzy_measure_pos` / `fuzzy_measure_pairs` | 模糊函数控制权重的变体 |

`measure_pos` 关键参数（与本项目 `Params` 一一对应）：
- `Sigma`：高斯平滑标准差（0.4~100，默认 1.0）→ 对应本项目写死的 `GaussianBlur(1×5)`；
- `Threshold`：最小边缘幅值（1~255，默认 30）→ 对应 `params_.threshold`；
- `Transition`：`'positive' | 'negative' | 'all'` → 对应 `Polarity::POSITIVE/NEGATIVE/ALL`；
- `Select`：`'all' | 'first' | 'last'` → 本项目是"每卡尺只取最强一条"，等价于最强的 single-select。

### 2.2 二维计量（2D Metrology）—— 现代 HALCON 推荐的"卡尺工具"
这是 HALCON 当前主推的完整卡尺方案（HDevelop 里对应 "Metrology" 助手）：

```
create_metrology_model
set_metrology_model_image_size
add_metrology_object_line_measure  / add_metrology_object_circle_measure
  (add_metrology_object_ellipse_measure / rectangle2_measure / generic)
apply_metrology_model
get_metrology_object_result
get_metrology_object_result_contour
```

- `add_metrology_object_line_measure`：输入线段起终点 + `MeasureLength1`（**垂直**于线的半搜索长，默认20）、`MeasureLength2`（**沿**线方向的半宽，默认5）、`MeasureSigma`（默认1.0）、`MeasureThreshold`（默认30）。测量区矩形**垂直于目标轮廓**——与本项目"沿线法线方向布置卡尺"完全同构。
- 泛化参数 `GenParamName/Value` 支持：`measure_transition`（正/负/all）、`measure_select`（first/last/all/strongest）、`measure_interpolation`（nearest_neighbor/bilinear/bicubic/uniform）、`num_measures`（卡尺个数）、`min_score`、`num_instances`（多实例）、`max_num_iterations`、`distance_threshold`、`rand_seed` 等。
- `get_metrology_object_result` 取结果：圆 → `['row','column','radius']`；线 → `['row_begin','column_begin','row_end','column_end']` 或 Hesse 法线式 `['nrow','ncolumn','distance']`；还可取 `'score'`（用于拟合的测量点数 / 最大测量区数）和 `'used_edges'`（实际参与拟合的亚像素边缘点）。
- 设置相机内参 + 测量平面后，结果**直接输出毫米坐标**。

### 2.3 亚像素边缘提取 + XLD 轮廓拟合（本项目提到的 `fit_line_contour_xld` 所在族）
流程：`edges_sub_pix`（Deriche/Lanser/Shen/Canny/Sobel，输出亚像素 XLD 轮廓）→ 可选 `smooth_contours_xld` / `gen_polygons_xld` / `split_contours_xld` → 几何拟合：

| 算子 | 拟合目标 | 算法 |
|---|---|---|
| `fit_line_contour_xld` | 直线 | `'regression'`(最小二乘)、`'huber'`、`'tukey'`(推荐)、`'drop'`、`'gauss'` |
| `fit_circle_contour_xld` | 圆 | `'algebraic'`(代数距离=Kasa类)、`'ahuber'`、`'atukey'`、`'geometric'`(几何距离，噪声下推荐)、`'geohuber'`、`'geotukey'` |
| `fit_ellipse_contour_xld` | 椭圆 | `'algebraic'` / `'geometric'` 及 huber/tukey 变体 |
| `fit_rectangle2_contour_xld` | 任意方向矩形 | 同上 |

`fit_line_contour_xld` 参数：`MaxNumPoints`（-1 用全部点）、`ClippingEndPoints`（裁掉轮廓首尾 N 个点，防预提取伪影）、`Iterations`（默认5）、`ClippingFactor`（默认2.0；huber/drop 典型 1.0，tukey 典型 2.0）。输出 `RowBegin/ColBegin/RowEnd/ColEnd` + Hesse 法线式 `(Nr, Nc, Dist)`。

> 注意：`fit_line_contour_xld` **不做轮廓分段**，要求输入轮廓恰好对应一条直线/圆；它属于"边缘已提取好之后的几何精拟合"环节，卡尺的"沿剖面找边"由 2.1/2.2 负责。两者可组合：**Metrology 内部就是 1D 测量 + 鲁棒拟合**，等于把 2.1 和 2.3 打包了。

---

## 3. 逐环节对比表

| 环节 | 本项目（OpenCV） | HALCON | 差距等级 |
|---|---|---|---|
| 测量区定义 | 每次 `warpAffine` 动态抠 ROI | `gen_measure_rectangle2` **一次性预计算**采样网格，可复用 | ★★★（速度） |
| 剖面投影 | `cv::reduce` 行平均 | 切片平均 + **亚像素位置采样**（含插值 nearest/bilinear/bicubic） | ★★ |
| 平滑 | 写死 `GaussianBlur(1×5)`（等价固定 σ≈1） | `Sigma` 参数化（0.4~100），且用**高斯导数**卷积 | ★★ |
| 边缘定位 | 一阶差分取最大 | 剖面与高斯导数卷积 → **亚像素零交叉/极值插值** | ★★★（精度核心） |
| 位置量化 | `edge_idx + 0.5`，**1 像素量化** | `measure_pos` 返回亚像素浮点坐标 | ★★★ |
| 极性 | `Polarity::POSITIVE/NEGATIVE/ALL` | `Transition='positive'/'negative'/'all'`（pairs 还有 `_strongest`） | —（等价） |
| 边缘选择 | 每卡尺只取最强一条 | `Select='first'/'last'/'all'`；metrology `measure_select` 支持 `'strongest'` | ★ |
| 成对测量 | 无 | `measure_pairs` 直接输出宽度/间隙（Intra/InterDistance） | ★★★（缺功能） |
| 直线拟合 | RANSAC(2点) + L2 最小二乘 | `fit_line_contour_xld`：regression/huber/tukey/drop/gauss，确定性鲁棒估计 | ★★ |
| 圆拟合 | RANSAC(3点) + Kasa(SVD 代数) | `fit_circle_contour_xld`：algebraic（=Kasa 类）/ geometric（几何距离）/ atukey / geotukey… | ★★ |
| 拟合端点处理 | 内点投影取 min/max t | `ClippingEndPoints` 裁首尾，`MaxNumPoints` 抽样加速 | ★ |
| 多实例 | 单次拟合 | Metrology `num_instances` + `min_score` 输出多个实例 | ★★★（缺功能） |
| 结果评价 | 仅 found 标志 | `score`（内点覆盖率）、`used_edges`、`get_metrology_object_result_contour` 可视化 | ★★ |
| 坐标系统 | 像素 | 可接相机内参/位姿 → **毫米** | ★★★（缺功能） |
| 可重复性 | RANSAC 随机数 → **结果不确定** | 鲁棒拟合确定性；metrology 可设 `rand_seed` | ★★ |
| 速度 | N 次 warpAffine + 逐像素循环 | 高度优化的测量算子，网格预计算 | ★★★ |

★ 越多 = 差距越大。前两项 ★★★ 是功能缺失，中间是精度/鲁棒性差距。

---

## 4. 关键差距分析（按重要性排序）

### 4.1 亚像素精度（最大差距）
本项目边缘位置取 `edge_idx + 0.5 - search_len/2`，`edge_idx` 是整数差分索引 → 结果被**量化到 1 像素**（半像素偏置）。即使后续拟合，量化误差也会残留在最终圆/线参数里（尤其在 search_len 较短、边缘只占几个像素时）。

HALCON 的亚像素做法（`measure_pos`）：1D 剖面先与**高斯核的一阶导数**卷积（等价 Canny/Deriche 一维版），边缘定位在**导数极值的亚像素插值位置**；对旋转矩形还在采样阶段用双线性/双三次插值。`edges_sub_pix` 更是把整幅图的边缘输出为亚像素 XLD 轮廓。

> 建议：在 OpenCV 实现里对差分峰附近做抛物线（或高斯）插值拟合，即可把量化误差从 1px 降到 ~0.05~0.1px。这是性价比最高的一处改进。

### 4.2 平滑/梯度模型
本项目 `GaussianBlur(1×5)` 后做一阶差分 = 固定 σ 的"平滑+差分"近似；HALCON 直接用**高斯导数的离散卷积**（σ 参数化），频域特性更干净，且 σ 可随测量区大小调（文档要求 σ ≤ 0.5×Length1）。HALCON 的 `Threshold` 是在高斯导数幅值上做阈值，语义更明确。

### 4.3 鲁棒拟合算法：RANSAC vs huber/tukey/geometric
- 本项目圆拟合的 `fitCircleKasa` 即 HALCON 的 `'algebraic'` 代数最小二乘。Kasa 对**小圆弧、点分布不均、噪声大**时圆心/半径偏差明显——HALCON 文档明确建议噪声大时用 `'geometric'`（几何距离，统计最优但更慢）。
- 本项目用 RANSAC 抗离群点：随机性导致**同图多次运行结果不同**；迭代次数/阈值靠经验定。HALCON 的 `'huber'/'tukey'/'drop'` 是**确定性**的 M-估计/剔除类鲁棒拟合，通过 `ClippingFactor` + `Iterations` 控制离群点剔除程度（tukey 直接剔除离群点并加权其余点，实践推荐）。
- RANSAC 的"先剔除离群、再最小二乘精化"思路在 HALCON 中对应 `'drop'`（剔除距回归线 > 平均距离×ClippingFactor 的点后重拟合）。

### 4.4 速度：测量区预计算
本项目每帧每个卡尺都要 `warpAffine`（30~40 次仿射变换 + 循环差分）。HALCON `gen_measure_rectangle2` 把旋转矩形的采样权重/坐标**算一次缓存**，后续 `measure_pos` 只是查表加权求和 + 卷积，速度差异显著。若测量区固定，OpenCV 侧同样可以预计算采样坐标表。

### 4.5 功能缺失（若要与 HALCON 对齐）
- **成对测量**（宽度/间隙）：本项目一次只取一条边；HALCON `measure_pairs` 或 metrology 的多实例可一次输出两侧边及间距。
- **多实例**：同一条线上出现多个目标（如多段焊缝、多个圆）时，HALCON metrology 用 `num_instances` + `min_score` 输出全部实例。
- **毫米坐标**：metrology 可设置相机参数/测量平面，直接给世界坐标，无需手动标定换算。
- **结果评分**：`score`（有效测量区占比）可作为检测可信度，本项目只有 `found` 布尔。

---

## 5. 与 HALCON 对齐的最小改造建议（OpenCV 侧）

1. **亚像素边缘**：差分峰附近抛物线插值（约 10 行代码），优先做。
2. **σ 参数化**：把写死的 `GaussianBlur(1×5)` 换成 `GaussianBlur(Size(1, k), sigma)`，k 随 sigma 自适应，sigma 进 `Params`。
3. **确定性鲁棒拟合**：把圆拟合的 RANSAC 换成"代数初值 + IRLS/Huber 迭代"或"剔除式（drop）重拟合"，直线拟合同理；或用 `cv::fitLine(DIST_HUBER/DIST_FAIR)` 替代 `DIST_L2` 精化步骤。
4. **测量区预计算**：固定角度/尺寸时缓存采样坐标，避免逐卡尺 warpAffine。
5. （可选）加 `score`：统计"检测到边的卡尺数 / 总卡尺数"，替代纯布尔 found。
6. （可选）`measure_pairs` 等价物：同一条剖面内按极性交替取正/负边缘配对，输出宽度。

---

## 6. HALCON 参考代码

### 6.1 用 2D Metrology 实现"线卡尺"（HDevelop）
```hdevelop
read_image (Image, 'fabrik')
create_metrology_model (MetrologyHandle)
get_image_size (Image, Width, Height)
set_metrology_model_image_size (MetrologyHandle, Width, Height)
* 线段起终点 + MeasureLength1=搜索半长(法向) MeasureLength2=投影半宽 MeasureSigma=1.0 MeasureThreshold=30
add_metrology_object_line_measure (MetrologyHandle, RowBegin, ColBegin, RowEnd, ColEnd, \
                                   40, 5, 1.0, 30, [], [], Index)
apply_metrology_model (Image, MetrologyHandle)
get_metrology_object_result (MetrologyHandle, Index, 'all', 'result_type', 'all_param', Line)
get_metrology_object_result (MetrologyHandle, Index, 'all', 'score', [], Score)
get_metrology_object_result_contour (Contour, MetrologyHandle, Index, 'all', 1.5)
```

### 6.2 用 2D Metrology 实现"圆卡尺"
```hdevelop
add_metrology_object_circle_measure (MetrologyHandle, Row, Col, Radius, 30, 5, 1.0, 30, \
                                     ['measure_transition','measure_select'], ['all','all'], Index)
apply_metrology_model (Image, MetrologyHandle)
get_metrology_object_result (MetrologyHandle, Index, 'all', 'result_type', 'all_param', Circle)
* Circle = [row, column, radius]
```

### 6.3 经典 1D 测量（单条卡尺）
```hdevelop
gen_measure_rectangle2 (Row, Col, Phi, Length1, Length2, Width, Height, 'bilinear', MeasureHandle)
measure_pos (Image, MeasureHandle, 1.0, 30, 'all', 'all', RowEdge, ColumnEdge, Amplitude, Distance)
* 或 measure_pairs 直接得宽度
measure_pairs (Image, MeasureHandle, 1.0, 30, 'all', 'all', Row1, Col1, Amp1, Row2, Col2, Amp2, IntraDist, InterDist)
close_measure (MeasureHandle)
```

### 6.4 亚像素边缘 + XLD 拟合（`fit_line_contour_xld` 标准用法）
```hdevelop
edges_sub_pix (Image, Edges, 'lanser2', 0.5, 20, 40)
gen_polygons_xld (Edges, Polygons, 'ramer', 2)
split_contours_xld (Polygons, Contours, 'polygon', 1, 5)
fit_line_contour_xld (Contours, 'tukey', -1, 0, 5, 2.0, RowBegin, ColBegin, RowEnd, ColEnd, Nr, Nc, Dist)
* 圆：fit_circle_contour_xld (Contours, 'geotukey', -1, 0, 0, 3, 2.0, Row, Column, Radius, StartPhi, EndPhi, PointOrder)
```

### 6.5 C++（HALCON/C++ 接口）
```cpp
HImage  image("fabrik");
HMetrologyModel mm;
mm.CreateMetrologyModel();
Hlong w, h; image.GetImageSize(&w, &h);
mm.SetMetrologyModelImageSize(w, h);
Hlong idx = mm.AddMetrologyObjectCircleMeasure(250.0, 250.0, 100.0,
                                               30, 5, 1.0, 30, HTuple(), HTuple());
mm.ApplyMetrologyModel(image);
HTuple circle = mm.GetMetrologyObjectResult(idx, "all", "result_type", "all_param");
// circle[0]=row, circle[1]=column, circle[2]=radius
```

---

## 7. 结论

- 本项目卡尺模块的**整体范式正确**（剖面投影 + 极性阈值 + 鲁棒拟合），与 HALCON 一维测量/计量同源；作为 OpenCV 侧的自研实现是合格的。
- 与 HALCON 相比主要落后在：**① 边缘定位无亚像素（1px 量化）② 固定平滑 σ 与一阶差分代替高斯导数 ③ 随机 RANSAC 代替确定性 huber/tukey/geometric 鲁棒拟合 ④ 无成对测量/多实例/评分/毫米坐标 ⑤ 每卡尺重复 warpAffine 而非预计算采样**。
- 若目的是"让自研模块达到 HALCON 卡尺的测量精度"，优先做第 5 节的 1/2/3 项；若目的是"直接获得 HALCON 卡尺全部能力"，本机已装 HALCON 24.11，直接用 2D Metrology 族算子替换 `LineCaliper::run` / `CircleCaliper::run` 内部实现即可（保留现有 `Params`/结果结构体做适配层）。
