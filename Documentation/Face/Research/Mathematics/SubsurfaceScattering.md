# Skin Response 与次表面散射

这个功能让脸颊和耳缘在保留美术暗部时获得少量柔和过渡。我们在漫反射预算内替换一部分表面响应。油脂镜面独立计算。回显 SSS 时另外显示距场、厚度与实际参与合成的权重。

## 理论和原生路径

皮肤的出射点可与入射点不同。BSSRDF 描述表面两点的光传输。局部平坦且近似均匀时，可分解边界 Fresnel、径向漫反射扩散和透射三部分。以 d>0 为经材质标定的扩散长度，双指数示例为

~~~text
R(r) = [exp(−r/d) + exp(−r/(3d))] / (8π d r)
∫₀∞ 2πr R(r) dr = (d + 3d) / (4d) = 1
~~~

r 与 d 用相同长度单位，实际采样对像素面积积分，并考虑表面反照率、均匀性、投影与遮挡，r=0 不能直接代成数值。d 由反照率和平均自由程的具体参数化给出。以上是 Burley/Christensen 近似核的归一化思路。包裹漫反射只改变方向响应，没有跨像素扩散。 [Christensen 与 Burley](https://doi.org/10.1145/2775280.2792555) · [Burley BSDF 课程](https://blog.selfshadow.com/publications/s2015-shading-course/burley/s2015_pbs_disney_bsdf_notes.pdf)

| 后端 | 研究映射与约束 |
| --- | --- |
| UE Subsurface Profile | 由有效着色模型、Profile 和屏幕路径处理皮肤散射。Mean Free Path Color、Distance、World Unit Scale 成组标定，用相同参考光程测剖面再校准。研究 UI 的距离用 mm，厘米接口换算为 mm/10；不要独立猜测 Profile 的内部字段尺度。若走屏幕扩散，把美术整形的可散射漫反射作为受控输入可减少重复能量；保留独立非散射的边图/眼唇，仍需实机门禁。 |
| UE Substrate | 可按平台选择 Slab Diffusion 或兼容 Profile，优先让距离含义落到厘米的 RGB Mean Free Path，再以 SSS MFP Scale 表达后端脚注的尺度控制。对指定穿透颜色可用 Transmittance-To-MeanFreePath helper。衰减、Opacity、厚度和路径可用性需在目标 RHI 上反查。Engine 不自动提供我们的脸部局部 SDF。 |
| NPR 独立轻量版 | 使用同像素 Wrap、通道厚度映射与少量受控填影。只需 N·L、距离、厚度、区域权重与合成后的开关量，适用于不支持跨表面扩散时。GPU 证据只验证此版。 |

[UE Subsurface Profile](https://dev.epicgames.com/documentation/unreal-engine/subsurface-profile-shading-model-in-unreal-engine) · [UE Substrate](https://dev.epicgames.com/documentation/unreal-engine/overview-of-substrate-materials-in-unreal-engine)

## 轻量版推导与能量

令 x=N_d·L。对 0≤a≤1，Wₐ(x)=max(x+a,0)/(1+a)²。因为 ∫₋ₐ¹(x+a)dx=(1+a)²/2，Wₐ 与 Lambert 的 max(x,0) 在 x∈[−1,1] 上积分同为 1/2；a=0 恢复原项。这是未加入几何遮挡、色彩和手绘影前的角度归一化，不能用来推断整张有遮蔽脸的总能量恒定。比如 x=−0.1、a=0.3，W≈0.118，原分支为 0。

原型用通道距离 d_RGB=d_mm×(1,0.66,0.39)，厚度 h_mm≥0。t=d_RGB/(d_RGB+h_mm+ε)，a=0.83t。散射染色 K 是在 1 与线性暖色 (1,0.78,0.64) 之间以 t 插值。已合成的脸部明暗 T 进入颜色 Tint(T)，皮肤暗部允许受控漏光 T_skin=mix(T,1,0.18t)。外部可见性 V_scene 在两条路径都乘入，0 时二者均为 0。这样皮肤可以跨美术明暗边有少量过渡，而遮挡全关不会被替换成新的直接光。

~~~text
A  = Cbase × Tint(T) × (1−F0) × V_scene
D0 = A × T × max(x,0)
Ds = A × T_skin × Wₐ(x) × K
D  = (1−e_skin) D0 + e_skin Ds
~~~

原型的 e_skin 是启用/资源有效 × 皮肤混合权重 × (1−0.65 m_skin)。距离为 0 时 Ds=D0，到期望精度内中性。环境和镜面另算。想增加逆光透射时，可用背灯项、遮罩和 Beer–Lambert A_t=exp(−h/λ)，以 e_trans 把 Ds 拆分为 (1−e_trans)Ds+e_trans D_trans，或让原生透射负责这份预算。λ 是校准的穿透长度，不能直接当作扩散半径。关闭可见性时若艺术家仍希望薄面出现透射，要分配单独的可见性预算并在后端说明。此透射路线和原生扩散没有在本阶段 GPU 验证。
