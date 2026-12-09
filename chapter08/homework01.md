# 第一题

**题目**：包括 $n$ 个关键码的 $m$ 阶 B-树在一次检索中最多涉及多少个结点？（要求写出推导过程。）

## 推导

设该 B-树的高度为 $h$（根为第 1 层，叶为第 $h$ 层）。一次检索从根走到某个叶子，每层最多访问 1 个结点，因此**最多涉及 $h$ 个结点**。问题转化为：含 $n$ 个关键码的 $m$ 阶 B-树，高度 $h$ 最大是多少？

要让树**尽量高**，就要让每层结点数**尽量少**。$m$ 阶 B-树的结点限制（$m$ 为最大孩子数）：

- 根结点：若非叶，至少 2 个孩子、至少 1 个关键码；
- 其他非叶结点：至少 $\lceil m/2\rceil$ 个孩子、至少 $\lceil m/2\rceil-1$ 个关键码；
- 所有叶子在同一层。

按"最瘦"的情形逐层计数：

| 层 | 结点数（最少） | 关键码数（最少） |
|:--:|:---|:---|
| 1（根） | 1 | 1 |
| 2 | 2 | $2(\lceil m/2\rceil-1)$ |
| 3 | $2\lceil m/2\rceil$ | $2\lceil m/2\rceil(\lceil m/2\rceil-1)$ |
| $\vdots$ | $\vdots$ | $\vdots$ |
| $h$（叶层） | $2\lceil m/2\rceil^{h-2}$ | $2\lceil m/2\rceil^{h-2}(\lceil m/2\rceil-1)$ |

关键码总数 $n$ 至少为各层之和。把除根外各层的关键码数相加：

$$
\begin{aligned}
n &\ge 1 + \sum_{i=2}^{h} 2\lceil m/2\rceil^{i-2}\left(\lceil m/2\rceil-1\right) \\
  &= 1 + 2\left(\lceil m/2\rceil-1\right)\cdot\frac{\lceil m/2\rceil^{h-1}-1}{\lceil m/2\rceil-1} \\
  &= 1 + 2\left(\lceil m/2\rceil^{h-1}-1\right) \\
  &= 2\lceil m/2\rceil^{h-1}-1.
\end{aligned}
$$

即

$$
\lceil m/2\rceil^{h-1}\le\frac{n+1}{2}
\quad\Longrightarrow\quad
h-1\le\log_{\lceil m/2\rceil}\frac{n+1}{2}.
$$

所以

$$
\boxed{h\le\left\lfloor\log_{\lceil m/2\rceil}\frac{n+1}{2}\right\rfloor+1}
$$

## 结论

含 $n$ 个关键码的 $m$ 阶 B-树，一次检索**最多涉及**

$$
\left\lfloor\log_{\lceil m/2\rceil}\frac{n+1}{2}\right\rfloor+1
$$

个结点（即树的高度 $h$ 的上界）。

## 验证

取 $m=3$（$\lceil m/2\rceil=2$）、$n=7$：$\lfloor\log_2(8/2)\rfloor+1=\lfloor\log_2 4\rfloor+1=2+1=3$。第二题构造的 3 阶 B-树插入 7 个关键码后高度恰为 3（根 `[52]` + 两层孩子），与该上界吻合。

## 说明

- 这个界是**上界**：实际检索涉及的结点数还取决于关键码分布，可能小于 $h$。
- 对比二叉平衡树（$m=2$ 不适用，因 $m\ge 3$）：B-树通过增大 $m$ 显著降低高度，这正是它适合外存索引的原因——$m=200$ 时，即便 $n=10^6$，$\lfloor\log_{100}(10^6/2)\rfloor+1\approx 4$，一次检索最多读 4 个磁盘页。
