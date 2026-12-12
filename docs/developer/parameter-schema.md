# 参数契约与校验

两个词先说清：**Schema** 规定字段合不合法，**Contract（契约）** 再规定字段的含义、单位和使用边界。我们两者都有。

## 1. 契约文件

| 文件 | 内容 |
| --- | --- |
| `Documentation/Schemas/NPRParameterContract.v1.json` | 视觉语义、默认值、硬域、推荐范围、适用材质、S58 候选映射 |
| `Documentation/Schemas/NPRStyleProfile.schema.v1.json` | Draft 风格 JSON 的结构和可用 ID |
| `NPRSemanticTypes.h` | C++ 稀疏覆写与映射质量类型（未评估、精确、近似、不支持），必须连同适用范围一起解读 |
| `Documentation/Face/FaceParameters.v1.json` | Face 强类型设置 |
| `Documentation/Eye/EyeParameters.v1.md` | Eye 语义、单位、默认和依赖，见 [Eye 参数与资源契约](eye-parameters.md) |
| `Documentation/ToonLight/ToonBackendContract.v1.json`、`Documentation/RimLight/MaterialParameters.v1.json`、`Documentation/Surface/SurfaceContract.v1.json` | 各后端的参数约定 |

每个模块的 `FNPR*Parameters::Validate` 是运行时输入边界：不合法就整次拒绝，旧值保留。

## 2. 自动参数参考

`Tools/docs.mjs` 不碰引擎资源。它读取 JSON 契约和 `NPROutlinePreset.h`、`NPRFaceParameters.h`、`NPREyeParameters.h` 等声明，记录相关源码的 SHA-256 指纹，生成[参数参考](../principled/parameters.md)。

```powershell
npm run docs:generate
npm run docs:check
npm run docs:build
```

- `check` 会重算参数页，和已保存的页面不同就失败，要求重新生成并人工审查。
- 新增语义 ID 时，先在 `Tools/docs.mjs` 补中文名称和解释；生成器会检查注解是否完整。
- 生成器是有限语法的 UPROPERTY 解析器，遇到不认识的声明会报错——要扩展解析器，不能跳过字段。
- 它不执行 C++、不验证材质二进制。`Validate()` 里的组合约束、后处理时序、预设迁移和图像结果需要人工检查。源码指纹变了只是“该复核了”的提醒。

## 3. 草案校验

`python Tools/verify_semantic_drafts.py` 检查参数 ID、有限数值、硬域、Draft 状态和报告来源指纹。它不是完整的 JSON Schema 验证器，也不验证画面。

范围里的 `null` 表示无界，不能改成 0。参数 ID、默认值或语义变化时，先设计迁移方案，保留旧输入兼容。
