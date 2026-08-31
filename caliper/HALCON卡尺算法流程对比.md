# 卡尺找线/圆：本项目实现 vs HALCON 关键算法流程对比

> 风格对齐：`shape_based_matching` 对比笔记（MyShapeMatchApi vs meiqua）
> 本项目源码：`caliper/Caliper.cpp`（OpenCV）；HALCON 依据：本机 HALCON 24.11 官方算子文档 + Solution Guide III-A（1D Measuring）官方算法描述

---

## 一、本项目 Caliper 算法流程（OpenCV）

### 单卡尺找边（detectSingleEdge，Caliper.cpp:59）

```
① 旋转矩形 ROI：warpAffine(center, angle-90°, size=side_width×search_len, INTER_LINEAR, BORDER_REPLICATE)
② 剖面投影：cv::reduce 按行平均 → 1×search_len 一维灰度剖面
③ 平滑：GaussianBlur(1×5)（σ 写死）
④ 梯度：一阶差分 diff[k] = profile[k+1] - profile[k]
⑤ 选边：按极性(正/负/双向)取 |diff| 最大且 > threshold 的整数索引 edge_idx
⑥ 定位：offset = (edge_idx + 0.5) - search_len/2  →  原图坐标 = center + offset·(cos, sin)
```

### 线卡尺装配（LineCaliper::run，Caliper.cpp:359）

```
沿用户线段 t = i/(N+1) 等距放 N 个卡尺，搜索方向 = 线段法线(角度+90°)
  → 每个卡尺出 1 个边缘点（像素级）
  → RANSAC 直线拟合：随机 2 点，迭代 100，内点阈值 2px
  → 内点 cv::fitLine(DIST_L2) 最小二乘精化 → 投影出端点
```

### 圆卡尺装配（CircleCaliper::run，Caliper.cpp:164）

```
以先验圆心/半径为基准，圆周等角 360°/N 放 N 个卡尺，沿径向搜索
  → 每个卡尺出 1 个边缘点（像素级）
  → RANSAC 圆拟合：随机 3 点 + Kasa(SVD 代数)解初值，迭代 200，内点阈值 2px
  → 内点 Kasa 再拟合精化 → 圆心/半径
```

---

## 二、HALCON 卡尺算法流程

### 2.1 经典 1D 测量（measure_pos / measure_pairs）

```
【准备阶段】gen_measure_rectangle2(Row, Col, Phi, Length1, Length2, ..., Interpolation)
     预计算"投影线"（垂直于测量主轴的切片）+ 亚像素采样权重 → MeasureHandle 复用
【测量阶段】measure_pos(Image, MeasureHandle, Sigma, Threshold, Transition, Select)
① 剖面投影：每条投影线取平均灰度 → 一维剖面（等价 side_width 平均；旋转 ROI 用
   nearest_neighbor / bilinear / bicubic 亚像素插值采样）
② 平滑：高斯滤波，标准差 = Sigma（参数化，0.4~100，要求 σ ≤ 0.5×Length1）
③ 梯度：剖面与高斯一阶导数卷积（幅值按 √(2π)·Sigma 归一化，使幅值≈灰度跳变）
④ 选边：一阶导数【全部局部极值】= 边缘候选；极值位置做亚像素插值
        |一阶导| > Threshold 才算有效边缘
⑤ 输出：亚像素边缘坐标(RowEdge, ColumnEdge) + 幅值 + 相邻边间距
        Transition='positive/negative/all'（极性）  Select='first/last/all'（选择）
        measure_pairs：边缘配对，直接输出 IntraDistance(宽度) / InterDistance(间隙)
```

### 2.2 2D Metrology（现代"卡尺工具"，线/圆）

```
【准备阶段】create_metrology_model → set_metrology_model_image_size
     → add_metrology_object_line_measure(RowBegin,ColBegin,RowEnd,ColEnd,
            MeasureLength1=法向半搜索长, MeasureLength2=切向半宽,
            MeasureSigma, MeasureThreshold,
            ['measure_transition','measure_select','measure_interpolation',
             'num_measures','measure_distance','min_score','num_instances',
             'max_num_iterations','distance_threshold','rand_seed'], [...])
     （圆：add_metrology_object_circle_measure 同构；测量区自动垂直于轮廓）
【测量阶段】apply_metrology_model(Image, MetrologyHandle)
     → 每个测量区内部走 measure_pos 同款剖面算法，出亚像素边缘点
     → 【鲁棒拟合】（Tukey/Huber 型加权最小二乘，确定性）→ 实例化结果
【取结果】get_metrology_object_result(MetrologyHandle, Index, 'all', 'result_type', 'all_param')
     线 → [row_begin, column_begin, row_end, column_end] 或 Hesse 式 [nrow, ncolumn, distance]
     圆 → [row, column, radius]
     另可查 'score'（参与拟合的测量区数/总测量区数）、'used_edges'（实际用到的亚像素点）
```

### 2.3 XLD 亚像素轮廓拟合（fit_line_contour_xld / fit_circle_contour_xld）

```
edges_sub_pix(Image, Edges, 'lanser2'/'canny'/..., Alpha, Low, High)
    → 亚像素 XLD 轮廓（滞后双阈值 + 轮廓连接）
fit_line_contour_xld(Contours, 'regression'/'huber'/'tukey'/'drop'/'gauss',
                     MaxNumPoints, ClippingEndPoints, Iterations, ClippingFactor)
    → 输出 RowBegin/ColBegin/RowEnd/ColEnd + Hesse 法线式 (Nr, Nc, Dist)
fit_circle_contour_xld(Contours, 'algebraic'/'ahuber'/'atukey'/'geometric'/'geohuber'/'geotukey',
                       MaxNumPoints, MaxClosureDist, ClippingEndPoints, Iterations, ClippingFactor)
    → 输出 Row, Column, Radius, StartPhi, EndPhi, PointOrder
```

---

## 三、关键流程差异速记表

| 环节 | 本项目 Caliper（OpenCV） | HALCON（measure / Metrology） |
|------|--------------------------|-------------------------------|
| 剖面采样 | warpAffine 抠 ROI + 行平均（双线性+REPLICATE） | **预计算投影线** + 亚像素采样（nearest/bilinear/bicubic 可选） |
| 平滑 | 写死 GaussianBlur(1×5) | Sigma 参数化高斯平滑（σ ≤ 0.5×Length1） |
| 梯度 | 一阶差分 diff[k]（1px 掩码） | 剖面与**高斯一阶导数**卷积（幅值归一化） |
| 边缘定位 | max 整数索引 → **1px 量化** | 一阶导数**全部局部极值 + 亚像素插值** |
| 阈值/极性 | threshold + Polarity 三态 | Threshold + Transition 三态 + Select(first/last/all) |
| 每卡尺选边 | 只取 1 条最强 | 多边缘候选；pairs 模式成对输出宽度/间隙 |
| 拟合（线） | RANSAC(2点,100次) + L2 精化 | fit_line_contour_xld：regression/huber/tukey/drop/gauss（确定性 IRLS） |
| 拟合（圆） | RANSAC(3点,200次) + Kasa 代数 | fit_circle：algebraic / **geometric(正交距离)** / atukey / geotukey |
| 拟合确定性 | ❌ 随机种子 → 结果不可复现 | ✅ 确定性；rand_seed 可控 |
| 准备阶段 | 无（每帧全量重算） | gen_measure_rectangle2 / metrology model **一次建好复用** |
| 结果评价 | found 布尔 + A/B/C/端点 | score + used_edges + Hesse 法线式 + 多实例 + 可输出毫米坐标 |
| 多目标 | ❌ 单实例 | ✅ num_instances + min_score |

**一句话总结**：流程骨架两者同源（剖面投影 → 阈值选边 → 几何拟合），真正的算法差异集中在三处——
**① 边缘定位模型**：HALCON 用「高斯一阶导数卷积 + 极值亚像素插值」（= 一维 Canny 最优检测器），本项目是「固定 σ 平滑 + 一阶差分取整」，差一个亚像素；
**② 鲁棒拟合**：HALCON 用确定性的 Huber/Tukey 加权最小二乘（IRLS），本项目是随机 RANSAC + L2/Kasa 精化；
**③ 圆拟合目标函数**：HALCON 可选 geometric（正交距离，Gander 类算法，小圆弧/噪声场景更准），本项目只有 Kasa 代数距离。

---

## 四、逐环节差异详解

### 4.1 边缘定位模型（最核心差异，决定精度上限）

```
本项目：  edge_idx = argmax_k | profile[k+1] - profile[k] |
          位置 = (edge_idx + 0.5 - search_len/2)          ← 整数索引，1px 量化

HALCON：  edge* = argmax_x | (G_σ * profile)'(x) |         ← 一阶导数局部极值
          位置 = x* 的亚像素插值（二阶导过零点的连续解）   ← 0.1px 量级
```

- HALCON 的官方手册原话："The subpixel precise positions of all local extrema of the first derivative are edge candidates."（Solution Guide III-A）
- 数学上：(G_σ*f)'(x)=0 等价于二阶导过零，等价于**一维 Canny**——高斯平滑 + 求导是线性算子，可合并为"直接用高斯导数核卷积剖面"，再对极值做亚像素插值（抛物线拟合）。
- 本项目"差分取最大"本质是高斯导数核在 σ→0、核长→2 的极限近似，且 argmax 只落在整数网格上。
- **影响**：1px 量化误差直接进入每条卡尺的边缘点，再进入 RANSAC 拟合结果。同一场景下 HALCON 可到 0.05~0.1px 重复精度，本项目受限于 ~0.3~0.5px（量化均匀分布的标准差 σ_q = 1/√12 ≈ 0.29px）。

### 4.2 剖面采样：预计算 vs 每帧重算

- HALCON `gen_measure_rectangle2` 在**准备阶段**把旋转矩形的投影线坐标和插值权重全部算好缓存，measure_pos 只是查表加权求和 + 一维卷积。测量区固定时（工业检测的常态），速度优势巨大；且可显式选插值方式：nearest_neighbor（最快）/ bilinear / bicubic（最准）。
- 本项目每帧对每个卡尺都 `warpAffine` 整块 ROI（30~40 次仿射变换）+ `BORDER_REPLICATE` 边界填充，边界处会引入伪灰度。
- 另外 HALCON 采样点在**原图亚像素位置**上插值，本项目是"先整块重采样、再整数行平均"，两次插值误差叠加。

### 4.3 平滑与幅值语义

- 本项目：`GaussianBlur(1×5)` 核长写死，σ 不可调；阈值 threshold 作用于**未归一化的差分**，其数值与边缘斜率和噪声水平耦合，跨图不可移植。
- HALCON：Sigma 参数化（文档要求 σ ≤ 0.5×Length1）；阈值作用于**归一化高斯导数幅值**（×√(2π)·σ），幅值近似等于灰度跳变大小，物理语义清晰、跨场景可迁移。

### 4.4 边缘选择策略

- 本项目：每个卡尺**硬编码只取最强一条**（注释里说明了是为喂 RANSAC 而设计的）。
- HALCON：剖面里所有超阈值极值都是候选，`Select='first'/'last'/'all'` 自由选择；`measure_pairs` 把相邻正/负边缘配成对，直接输出宽度（IntraDistance）和间隙（InterDistance）；Metrology 的 `measure_select` 还有 `'strongest'` 模式。
- **影响**：本项目无法做"宽度/间隙"这类双边缘测量；遇到同一剖面内出现两条边缘（如划痕、反光毛边）时，最强的可能不是想要的边，没有回退策略。

### 4.5 拟合算法：RANSAC vs 确定性鲁棒加权最小二乘

```
本项目（RANSAC）：
  目标 = 最大化硬阈值内点数（|dist| < 2px）
  流程 = 随机采样最小子集 → 计数内点 → 迭代 100/200 次 → 内点 L2 精化
  特点 = 随机（同图多跑结果不同）、需调迭代次数与硬阈值、低内点率时样本质量不稳

HALCON（Huber/Tukey，fit_line_contour_xld 与 Metrology 内部）：
  目标 = min Σ ρ(r_i / (c·σ_robust))，ρ 为 Huber/Tukey 权函数（M-估计）
  流程 = 迭代重加权最小二乘（IRLS），σ_robust 由鲁棒误差统计估计
  参数 = Iterations（默认5）+ ClippingFactor（huber/drop 典型 1.0，tukey 典型 2.0）
  特点 = 确定性、无需硬阈值、离群点按权重连续衰减（tukey 直接剔除并加权其余点）
```

- 对应关系：RANSAC 的"先剔后拟合"≈ HALCON `'drop'`（剔除距拟合线 > 平均距离×ClippingFactor 的点后重拟合）；但 drop 是确定性的，RANSAC 是随机的。
- HALCON 官方推荐 tukey 为默认（fit_line_contour_xld 默认 Algorithm='tukey'）。

### 4.6 圆拟合目标函数：代数 vs 几何

```
本项目（Kasa 代数，fitCircleKasa）：
  min Σ (xᵢ² + yᵢ² + Dxᵢ + Eyᵢ + F)²   → SVD 解线性系统
  距离度量 = 代数距离（带权偏置），对 小圆弧/点分布不均/大半径 时圆心半径估计偏置明显

HALCON 'geometric'（fit_circle_contour_xld）：
  min Σ ( √((xᵢ-cx)² + (yᵢ-cy)²) - R )²  → 正交(几何)距离，Gauss-Newton 迭代
  统计最优，噪声大时官方推荐；'geohuber'/'geotukey' 加鲁棒权重
```

- 本项目只有在 RANSAC 内点很多且分布均匀时，Kasa 精化才接近无偏；这也是"同是拟合圆，结果差多少"的最大来源之一。

### 4.7 准备阶段与工程形态

| 形态 | 本项目 | HALCON |
|---|---|---|
| 准备/测量分离 | ❌ 每次 run() 全量重算 | ✅ 测量对象/计量模型一次创建，apply 只做测量 |
| 可复用性 | 无句柄概念 | MeasureHandle / MetrologyHandle 跨帧复用 |
| 多实例 | 单目标 | num_instances + min_score 多目标 |
| 坐标 | 像素 | 设相机内参+测量平面后直接毫米 |
| 评分 | found 布尔 | score（测量区覆盖率）、used_edges |
| 并行 | 单线程串行 | 算子 reentrant，可多线程并行 |

---

## 五、论文/出处支撑（背景参考）

> HALCON 官方文档本身不直接引用论文，以下是"算法 → 经典文献"的对应关系，供追溯算法来源。

| HALCON 算法环节 | 经典文献 |
|---|---|
| 1D 剖面"高斯平滑 + 一阶导数极值"亚像素定位（measure_pos 核心） | J. Canny, *A Computational Approach to Edge Detection*, IEEE TPAMI 8(6), 1986（高斯导数 = 最优阶跃边缘检测器；measure 是其 1D 版） |
| edges_sub_pix 的递归滤波器（deriche/shen/lanser） | R. Deriche, *Using Canny's criteria to derive a recursively implemented optimal edge detector*, IJCV 1(2), 1987；J. Shen, S. Castan, *An optimal linear operator for step edge detection*, CVGIP 54(2), 1992 |
| 细线/曲线提取 lines_gauss | C. Steger, *An Unbiased Detector of Curvilinear Structures*, IEEE TPAMI 20(2), 1998 |
| 形状匹配（你笔记里 meiqua 引用的那篇） | C. Steger, *Similarity Measures for Occlusion, Clutter, and Illumination Invariant Object Recognition*, DAGM 2001 (LNCS 2191) |
| fit_*_contour_xld 的 'huber'/'tukey' 鲁棒拟合（Metrology 内部同款） | P.J. Huber, *Robust Estimation of a Location Parameter*, Ann. Math. Statist. 35(1), 1964；A.E. Beaton, J.W. Tukey, *The Fitting of Power Series, Meaning Polynomials, Illustrated on Band-Spectroscopic Data*, Technometrics 16(2), 1974（bisquare 权） |
| fit_circle 'algebraic'（= 本项目的 Kasa） | I. Kasa, *A Circle Fitting Procedure and Its Error Analysis*, IEEE Trans. Instrum. Meas. 25(1), 1976 |
| fit_circle 'geometric' 正交距离圆拟合 | W. Gander, G.H. Golub, R. Strebel, *Least-Squares Fitting of Circles and Ellipses*, BIT 34(4), 1994 |
| measure/metrology 整套算法说明书 | C. Steger, M. Ulrich, C. Wiedemann, *Machine Vision Algorithms and Applications*, Wiley-VCH（HALCON 团队专著，书内 1D/2D 测量章节与算子一一对应） |

---

## 六、结论

- **流程骨架相同**：两边的卡尺都是「垂直方向投影剖面 → 阈值选边 → 几何拟合」，不存在范式级差异（不像 shape matching 有"旋转图 vs 旋转特征/浮点 NCC vs 查表"这种路线分歧）。
- **真正的算法级差异只有三处**，且每一处都有明确的经典文献对应：
  1. **边缘定位**：高斯导数卷积 + 亚像素极值插值（Canny 1986） vs 一阶差分取整 —— 精度上限的差距；
  2. **鲁棒拟合**：确定性 Huber/Tukey IRLS（Huber 1964 / Beaton-Tukey 1974） vs 随机 RANSAC + L2 —— 可重复性与离群点处理的差距；
  3. **圆拟合目标**：geometric 正交距离（Gander et al. 1994） vs Kasa 代数距离 —— 小圆弧/噪声场景的偏差差距。
- 其余差距（预计算采样网格、Select/Transition 策略、measure_pairs 成对测量、score、多实例、毫米坐标）属于**工程完备性**，不是算法路线差异。

> 若要把本项目改到 HALCON 同等精度：先给 `detectSingleEdge` 加"高斯导数卷积 + 极值抛物线插值"（约 20 行），再把 RANSAC 换成确定性 IRLS（Huber/Tukey），圆拟合增加 geometric 目标函数——这三步做完，算法层面就与 HALCON 对齐了。
