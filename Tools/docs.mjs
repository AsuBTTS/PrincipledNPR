// No UE mutation. Sync standalone Documentation originals and generate reference data.
import fs from 'node:fs'
import path from 'node:path'
import crypto from 'node:crypto'
import { fileURLToPath } from 'node:url'
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..')
const read = p => fs.readFileSync(path.join(root, p), 'utf8').replace(/\r\n/g, '\n')
const json = p => JSON.parse(read(p))
const hash = p => crypto.createHash('sha256').update(read(p)).digest('hex')
const write = (p, data) => { fs.mkdirSync(path.dirname(path.join(root,p)), {recursive:true}); fs.writeFileSync(path.join(root,p), data) }
const esc = v => String(v ?? '未声明').replaceAll('|','&#124;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('\n',' ')
const code = v => '`' + esc(v) + '`'
const contractPath = 'Documentation/Schemas/NPRParameterContract.v1.json'
const headerPath = 'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPROutlinePreset.h'
const eyeHeaderPath = 'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPREyeParameters.h'
const cppPath = 'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPROutlinePreset.cpp'
const builderPath = 'Tools/create_outline_backend_assets.py'
const contract = json(contractPath)
const faceHeaderPath = 'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRFaceParameters.h'
const faceContractPath = 'Documentation/Face/FaceParameters.v1.json'
const sourcePaths = [contractPath, headerPath, cppPath, builderPath, eyeHeaderPath,
  faceHeaderPath, faceContractPath,
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRFaceParameters.cpp',
  'Tools/Face/verify_face_atlas_sampling.py',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRFaceDistanceAtlas.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRFaceDistanceAtlas.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Public/NPRFaceBakeLibrary.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceBakeLibrary.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceDistanceTransform.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceMeshBake.cpp',
  'Tools/Face/verify_face_bake.py',
  'Tools/Face/build_face_shadow_function.py',
  'Tools/Face/build_face_sdf_response.py',
  'Tools/Face/build_face_material.py',
  'Tools/Face/FaceNormal.hlsl',
  'Tools/Face/FaceLighting.hlsl',
  'Tools/Face/verify_face_character.py',
  'Tools/Face/verify_face_persistence.py',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRFaceBinding.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingFace.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceEditorUI.cpp',
  'openspec/changes/add-face-specialization/tasks.md',
  'Documentation/Eye/EyeParameters.v1.md',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPREyeParameters.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPREyeBinding.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPREyeMaterial.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingEye.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPREyeMaterialBuilder.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPREyeEditorUI.cpp',
  'Tools/Eye/EyeOptics.hlsl',
  'Tools/Eye/create_eye_appearance.py',
  'Tools/Eye/verify_eye_optics.py',
  'Documentation/ToonLight/ToonBackendContract.v1.json',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRToonParameters.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRToonParameters.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRToonContractTests.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRToonBindingTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRToonBackend.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRToonBackend.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRToonEditorOptions.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRToonEditorUI.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRToonEditorUI.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRToonBackendTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRToonRenderTests.cpp',
  'Documentation/Surface/SurfaceContract.v1.json',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRSurfaceRecipe.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRSurfaceRecipe.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRSurfaceComposerTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRSurfaceRenderTests.cpp',
  'Tools/create_surface_master_assets.py',
  'Tools/audit_surface_master_assets.py',
  'Tools/check_surface_validation.py',
  'Tools/create_rim_light_assets.py',
  'Documentation/RimLight/MaterialParameters.v1.json',
  'Documentation/RimLight/OriginalSurfaceBinding.v1.json',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRRimParameters.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRRimParameters.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRRimContractTests.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRStyleBindingComponent.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRRimBindingTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRRimRenderTests.cpp',
  'Tools/rim_light_contract.py',
  'Tools/verify_rim_light_contract.py',
  'Tools/audit_rim_light_contract.py',
  'Tools/check_rim_binding_images.py',
  'Tools/verify_rim_binding_python.py',
  'Documentation/Schemas/NPRStyleProfile.schema.v1.json',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPROutlineMeshCustomization.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPROutlineActorComponent.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPROutlineActorComponent.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPROutlineComponent.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRSemanticTypes.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRStyleProfile.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleProfile.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRStyleProfileTests.cpp',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/Tests/NPRRimProfileBindingTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRRimEditorOptions.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRRimEditorUI.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRRimMaterialBuilder.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRRimMaterialBuilder.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRRimOriginalMaterialTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRRimEditorUI.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRCharacterPreview.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPRModulationEditorLibrary.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Public/NPRModulationEditorLibrary.h',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/Tests/NPRRimPreviewRenderTests.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPROutlineEditorUI.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRMaterialProfile.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRBackendStylePackage.h',
  'Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingComponent.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPROutlineEditorUI.cpp',
  'Plugins/PrincipledNPR/Source/NPREditor/Private/NPROutlineEditorLibrary.cpp']
function outlineRows() {
  const h=read(headerPath), structs=[...h.matchAll(/struct NPRRUNTIME_API (FNPROutlineEdgeWidthScales|FNPROutlineSettings)\s*\{([\s\S]*?)\n\};/g)]
  if(structs.length!==2) throw Error('Outline struct parser needs review')
  const rows=[]
  for(const [,name,body] of structs) {
    const declarations=[...body.matchAll(/UPROPERTY\(([\s\S]*?)\)\s*([\w:<>]+)\s+(\w+)\s*(?:=\s*([^;]+))?;/g)]
    if(declarations.length!==(body.match(/UPROPERTY\(/g)||[]).length) throw Error('Unparsed UPROPERTY: '+name)
    for(const [,meta,type,field,initial] of declarations) {
      const value = key => meta.match(new RegExp(key+'\\s*=\\s*"([^"]*)"'))?.[1]
      rows.push([name+'.'+field, type, initial?.trim() || (field==='EdgeWidthScales'?'Silhouette=1, FeatureBoundary=1':field==='WidthMask'?'nullptr（UObject 零初始化）':'未显式初始化'), [value('ClampMin'),value('ClampMax')].some(Boolean)?`[${value('ClampMin')??'未声明'}, ${value('ClampMax')??'未声明'}]`:'见 Validate / 类型约束',value('EditCondition')||'—'])
    }
  }
  return rows
}
const range = a => a ? '['+a.map(v=>v===null?'无界':v).join(', ')+']' : '无硬域'
const parameterNotes = {
  TerminatorDotCenter: ['明暗交界位置', '调整明暗交界相对受光方向的位置；这里比较的是表面朝向和光线方向的点积，不是阴影贴图偏移。'],
  TerminatorDotHalfWidth: ['明暗过渡半宽', '控制明暗交界从亮到暗的过渡宽度；设为 0 时仍保留像素级抗锯齿。'],
  SpecHalfAngleRad: ['高光覆盖角', '从光线方向与观察方向的中间方向起，量到高光降为峰值一半的角度，用来描述高光大小；头发材质按发束方向计算。'],
  SpecEdgeSoftness: ['高光边缘柔度', '控制高光边缘从清晰到柔和的变化；实际过渡角度会随观察和受光角度改变。'],
  SpecPeakScale: ['高光亮度倍率', '调整高光峰值的线性亮度；改变峰值不保证高光总能量保持不变。'],
  NormalDetailStrength: ['细节法线强度', '控制法线贴图带来的细小凹凸对光照的影响；它与大形状法线融合是两项独立控制。'],
  MacroNormalBlend: ['形体法线融合', '把表面朝向逐渐混合到资产制作的引导法线，用来简化大形状受光；没有这份引导数据时不能使用。'],
  RimGrazingAngleRad: ['亮边宽度（延伸角）', '控制亮边从轮廓向表面内部延伸的角度，不是屏幕像素宽度。材质实例用度数编辑，函数输入与语义值保留弧度。'],
  RimEdgeHalfWidthRad: ['边缘柔和度（过渡半宽）', '控制亮边过渡中心两侧的角度范围；0 仍保留像素抗锯齿。'],
  RimPeakScale: ['边缘光强度', '对额外边缘光贡献乘上线性倍率，0 关闭；当前独立材质未接入完整语义解析和原生阴影可见度。'],
  RimColor: ['边缘光颜色', '额外边缘光的线性 RGB 颜色，与边缘光强度相乘；Alpha 不参与计算，不归一化颜色亮度。旧风格缺字段时用白色；旧标量 Patch 不负责保存 RGB。'],
  FaceAngularBiasRad: ['面部明暗位置偏移', '沿面部角度数据移动明暗交界；正值会让面部变暗的位置向后推迟。'],
  FaceAngularHalfWidthRad: ['面部明暗过渡半宽', '控制面部明暗交界的角度过渡范围；它不是屏幕上的模糊或羽化宽度。'],
  HairShiftAngleRad: ['发丝高光偏转角', '在发束切线与法线组成的平面内转动高光方向；正负方向取决于资产记录的发根到发梢方向。'],
  StrandAnisotropy: ['发束高光拉伸', '让高光沿发丝方向变成长条；这是统一参数的视觉控制，不等同于 UE 原生各向异性设置。'],
  OutlineWidthPx: ['描边宽度（像素）', '描述最终输出画面中的描边像素宽度，需要独立描边实现；目前尚未自动连接到现有 Outline 控制。'],
  MatCapWeight: ['MatCap 混合权重', '按槽缩放 MatCap 光泽贡献，或控制原表面颜色与混合结果的插值比例。启用后使用所选贴图和遮罩。'],
  ChromaScale: ['颜色饱和度倍率', '控制颜色鲜艳程度的倍率；完整实现前还要确定颜色计算方式和如何保持亮度，这项草案目前关闭。'],
}
const unitNames = {
  unitless_signed_dot: '无单位的有符号受光点积',
  unitless_signed_dot_half_width: '无单位的受光点积半宽',
  radian: '弧度（rad）',
  linear_scene_multiplier: '场景线性亮度倍率',
  linear_scene_rgb: '场景线性 RGB（三个分量）',
  unitless: '无单位比例',
  output_resolution_pixel: '最终输出画面的像素（px）',
}
const materialNames = {Generic:'通用',Face:'面部',Hair:'头发'}
const degrees = value => {
  const d=value*180/Math.PI
  return (Number.isInteger(d)?String(d):d.toFixed(1).replace(/\.0$/,''))+'°'
}
const parameterValue = (value,p) => value===null?'无界':Array.isArray(value)?`RGB(${value.join(', ')})`:p.unit==='radian'?`${value} rad（约 ${degrees(value)}）`:value
const parameterRange = (values,p) => values ? '['+values.map(v=>parameterValue(v,p)).join(', ')+']'+(p.domainApplication==='per_component'?'（每通道）':'') : '无硬域'
const mappingNotes = {
  TerminatorDotCenter: '明暗交界位置：在特定单光源条件下可以换算到后端色阶中心坐标；坐标换算准确，不代表最终画面已经匹配。',
  TerminatorDotHalfWidth: '明暗过渡半宽：需要继续校准查找表、过滤方式和抗锯齿，当前只能近似对应。',
  SpecHalfAngleRad: '高光覆盖角：需要拟合后端的粗糙度和高光色阶；不能简单用“1 减粗糙度”代替高光大小。',
  SpecEdgeSoftness: '高光边缘柔度：观察方向、灯光方向和粗糙度会一起影响结果，需要通过测量校准。',
  SpecPeakScale: '高光亮度倍率：现有反射率或 F0 不是独立的高光峰值控制，需要额外标定。',
  MacroNormalBlend: '形体法线融合：只有资产确实提供预先制作的引导法线时，才能通过预处理实现。',
  FaceCriticalAzimuthTerminatorPerLight: '逐灯面部明暗交界：当前后端没有公开接口，让我们按每盏灯分别替换面部遮罩或受光点积。',
  FaceKeyLightOffsetBridge: '面部主光偏移：这是近似候选方案，还需要校准有效范围、反向换算和贴图坐标接缝。',
  HairShiftAngleRad: '发丝高光偏转角：改共享法线会同时改变漫反射和间接光；只改切线也不能独立移动这项高光。',
  StrandAnisotropy: '发束高光拉伸：后端原生高光和统一参数描述不同，需要按发丝流向测量校准。',
  HairAngularLobeAllViews: '所有视角的发丝高光：目前无法证明后端原生高光与色阶可以在所有视角重现参考响应。',
  RimGrazingAngleRad: '边缘光延伸角：当前后端没有独立对应字段；单独加亮边缘也不会自动得到正确的遮挡效果。',
  OutlineWidthPx: '描边宽度：需要使用独立几何或屏幕描边模块，不能直接当作 ToonProfile 的表面参数。',
}
const qualityNames = {Exact:'限定条件内准确',Approximate:'近似',Unsupported:'当前接口不支持'}
const scopeNames = {CoordinateOnly:'只对应坐标',Appearance:'最终外观',DataPreprocessing:'数据预处理',NativePublicInterface:'引擎公开接口',CandidateOnly:'候选方案',IndependentNativeLobeShift:'独立高光方向',ExactReferenceReproduction:'完整复现参考效果',ToonProfileField:'ToonProfile 参数字段'}
const implementationNames = {NotImplemented:'未实现',NotRun:'未运行验证',Implemented:'已实现',Partial:'限定条件已验证'}
let generated = '# 参数参考（自动生成）\n\n<!-- Generated by Tools/docs.mjs; do not edit. -->\n\n'
if(Object.keys(parameterNotes).length!==contract.parameterDefinitions.length || contract.parameterDefinitions.some(p=>!parameterNotes[p.id])) throw Error('Chinese parameter annotations must cover every semantic parameter')
generated += '完整语义契约仍处于草案、未标定。Toon Light 已接通五个 Generic 参数的解析、S58 转换与不可变包绑定，具体条件见 [Toon Light](../features/toon-shading.md)；Face/Hair 等专用语义尚未接通。Rim 已有独立材质与四项参数契约，见 [Rim Light](../features/rim-light.md)。表中英文 ID 和原始取值保留以便对照源码；弧度值后附角度近似值。推荐范围用于设计参考，不会自动限制输入。\n\n| 参数 ID / 中文名称 | 类型 / 单位 | 默认值 | 硬域 | 推荐范围 | 适用材质 | 中文解释（附原契约语义） |\n| --- | --- | --- | --- | --- | --- | --- |\n'
for(const p of contract.parameterDefinitions) {
  const note=parameterNotes[p.id]
  const name=code(p.id)+'<br><strong>'+esc(note[0])+'</strong>'
  const unit=`${p.valueType==='linear_rgb'?'RGB / number[3]':'number'} / ${unitNames[p.unit]??p.unit} (${code(p.unit)})`
  const def=parameterValue(p.schemaDefault,p)
  const materials=p.materialProfiles.map(m=>materialNames[m]??m).join('、')+' ('+p.materialProfiles.join(', ')+')'
  const explanation=esc(note[1])+'<br><small>原契约：'+esc(p.semantic)+'</small>'
  generated += '| '+[name,unit,def,parameterRange(p.hardDomain,p),parameterRange(p.recommendedRange,p),materials,explanation].join(' | ')+' |\n'
}
generated += '\n单位说明：`N·L` 表示表面朝向和光线方向的点积，数值越大越朝向光源；弧度是角度的一种单位，表内原值保留弧度并附常见角度近似；“场景线性倍率”是在画面亮度处理前乘上的数值；“最终输出像素”指目标图像分辨率中的像素。\n\n词语说明：法线表示表面朝向，切线表示表面上的方向；Fresnel（菲涅耳效应）指反光随观看角度变化，F0 是正对表面时的反射基准；GI 是环境反弹形成的间接光；GGX 是常用的表面反光计算方法；LUT 是把数值对应关系预先存好的查找表；AA 是减少边缘锯齿的抗锯齿处理。\n'
const outlineNotes={Silhouette:['外轮廓线宽倍率','角色最外侧轮廓的线宽倍率。'],FeatureBoundary:['区域边界线宽倍率','人工指定区域边界的线宽倍率；不会自动查找折痕。'],Method:['描边方法','选择关闭、反向壳或屏幕空间描边方法。'],Color:['描边颜色','描边颜色，按线性 RGBA 数值传给材质。'],WidthPixels:['屏幕像素宽度','屏幕空间方法使用的描边宽度，单位为输出像素。'],HullWidthCm:['模型外扩宽度','反向壳方法使用的模型外扩宽度，单位为厘米。'],WidthEdgeSource:['宽度来源','指定当前线宽采用哪类边缘来源。'],EdgeWidthScales:['边缘宽度倍率','分别调整轮廓线和人工区域边界的宽度倍率。'],LocalWidthScale:['局部宽度倍率','当前控制层级的局部倍率；最深层已勾选的覆写生效。'],DepthBiasCm:['深度容差','屏幕空间描边的深度容差，用于抑制被其他物体挡住的线。'],bUseVertexColorWidth:['使用顶点色控制宽度','是否使用模型顶点颜色的 R 通道控制局部线宽。'],bUseWidthMask:['使用贴图遮罩宽度','是否启用贴图来控制局部线宽。'],WidthMask:['线宽遮罩贴图','启用线宽遮罩时读取的纹理资产。']}
const outline=outlineRows()
if(outline.length!==Object.keys(outlineNotes).length || outline.some(row=>!outlineNotes[row[0].split('.').at(-1)])) throw Error('Chinese Outline annotations must cover every Outline field')
generated += '\n## Outline 强类型设置\n\n这些字段已接入独立模块；不是 JSON 语义 ID 的自动 Resolver。范围列来自 UPROPERTY，实际组合约束见 [Outline](../features/outline.md)。\n\n| C++ 字段 | 中文名称 | 类型 | 声明默认值 | 声明范围 | 编辑依赖 | 中文用途 |\n| --- | --- | --- | --- | --- | --- | --- |\n'
for(const row of outline) { const note=outlineNotes[row[0].split('.').at(-1)]; generated+='| '+[row[0],note[0],...row.slice(1),note[1]].map(esc).join(' | ')+' |\n' }
const eyePurposes = {
  Bone: '使用一根现有眼骨驱动空间；空值使用组件空间。',
  Center: '记录眼球局部中心，支持世界空间瞄准和近景定位。',
  Forward: '明确角膜朝外方向。',
  Up: '明确眼部竖直方向，由朝外和朝上确定第三轴。',
  Radius: '记录真实虹膜半径，厘米，用于建立角色尺度。',
  UVChannel: '选择与指定眼部区域对应的网格 UV。',
  RegionCenter: '在网格纹理中标记该眼区域的中心。',
  RegionExtent: '指定区域的半宽与半高，控制双眼分区域。',
  bMirrorU: '翻转该眼的 U 方向及相应视线水平分量。',
  bPhysicalLayers: '标记模型已准备真实的内层虹膜和外层角膜，允许选择 Geometry。',
  bEnabled: '开关 Eye 外观，关闭时恢复绑定前表面。',
  DepthMode: '选择继承、固定 UV、直线求交、近似折射、高度场或模型几何。',
  EyeMask: '在区域内再乘指定纹理通道的遮罩。',
  MaskChannel: '在眼部遮罩中选择 R、G、B 或 A。',
  IrisDepth: '以虹膜半径为基准的内陷量，0 保持原采样坐标。',
  IrisConcavity: '让虹膜中心相对边缘进一步内陷。',
  CorneaCurvature: '以虹膜半径为基准的角膜拱高。',
  CorneaIOR: '改变折射方向，1 对应直线。',
  MaxOffset: '按虹膜直径限制采样偏移。',
  GrazingFade: '让近侧视采样逐渐回到有效范围。',
  DepthMap: '用选定通道描述 POM 向内的相对深度。',
  DepthMapChannel: '选择打包高度图的 R、G、B 或 A 通道，默认 R。',
  POMMinSteps: '指定朝向镜头时深度场搜索的最少步数。',
  POMMaxSteps: '指定侧视深度场搜索的最多步数。',
  IrisTexture: '在内层交点读取的虹膜颜色。',
  IrisMask: '在同一交点读取的虹膜覆盖率。',
  IrisCenter: '指定虹膜在颜色与数据纹理图集中的中心。',
  IrisExtent: '指定图集的半宽和半高。',
  IrisScale: '调节虹膜覆盖范围。',
  IrisTint: '在场景线性空间乘以虹膜颜色。',
  IrisBrightness: '统一缩放虹膜的输出亮度。',
  IrisContrast: '围绕中值改变虹膜纹理的对比。',
  GradientColor: '定义虹膜纵向渐变的目标色。',
  GradientStrength: '控制纵向渐变贡献。',
  LimbusColor: '指定虹膜外缘环的颜色。',
  LimbusWidth: '控制虹膜外缘环的宽度。',
  LimbusSoftness: '控制外缘环的柔和过渡。',
  PupilMode: '选择烘焙瞳孔、程序椭圆和自定义遮罩。',
  PupilMask: '用独立纹理定义瞳孔形状。',
  PupilRadius: '按虹膜半径控制程序瞳孔的大小。',
  PupilAspect: '改变椭圆瞳孔的宽高比。',
  PupilColor: '给可分离的瞳孔着色。',
  PupilSoftness: '控制程序瞳孔边缘的柔度。',
  CorneaRoughness: '改变受光角膜的镜面光斑宽度。',
  CorneaSpecular: '控制受光角膜的镜面贡献。',
  CorneaNormal: '提供独立角膜法线纹理。',
  bHighlightEnabled: '开关艺术高光的贡献。',
  HighlightMode: '指定固定、随视角或场景受光的光斑路径。',
  HighlightTexture: '为光斑提供纹理颜色。',
  HighlightMask: '限制光斑纹理的形状。',
  HighlightColor: '独立调整光斑的线性 RGB。',
  HighlightStrength: '控制主光斑的强度。',
  HighlightPosition: '指定光斑在外层眼部 UV 的位置。',
  HighlightSize: '用 UV 半宽及半高指定光斑大小。',
  HighlightRotation: '在外层眼部 UV 上旋转光斑。',
  HighlightSoftness: '控制程序光斑边缘的软硬。',
  HighlightDepthOffset: '增加独立的艺术化视差。',
  AdditionalHighlight: '控制第二个光斑的贡献。',
  ScleraTint: '给虹膜外的眼白染色。',
  ScleraShade: '独立乘暗眼白。',
  LidMask: '提供眼睑附近的覆盖纹理。',
  LidColor: '指定眼睑阴影的暗化乘色。',
  LidStrength: '控制眼睑阴影覆盖混合权重。',
  LidSoftness: '控制程序眼睑覆盖边缘的过渡。',
  LidOffset: '偏移程序眼睑阴影覆盖位置。',
  LightingInfluence: '改变受光表面颜色与独立发光颜色的分配。',
  EmissionColor: '指定虹膜额外发光颜色。',
  EmissionStrength: '在场景线性空间缩放虹膜额外发光。',
}
const eyeStructs = [...read(eyeHeaderPath).matchAll(/struct NPRRUNTIME_API (FNPREyeFrame|FNPREyeParameters)\s*\{([\s\S]*?)\n\};/g)]
if (eyeStructs.length !== 2) throw Error('Eye struct parser needs review')
const parsedEyeFields = new Set()
generated += '\n## Eye 强类型设置\n\nEye 颜色外观可继承风格，角色绑定提供眼球朝向和 UV 分区。表内范围来自声明，额外资源和后端约束见 [Eye 参数契约](../developer/eye-parameters.md)。\n\n| C++ 字段 | 中文名称 | 类型 | 声明默认值 | 声明范围 | 编辑依赖 | 中文用途 |\n| --- | --- | --- | --- | --- | --- | --- |\n'
for (const [,structName,body] of eyeStructs) {
  const declarations = [...body.matchAll(/UPROPERTY\(([\s\S]*?)\)\s*([\w:<>]+)\s+(\w+)\s*=\s*([^;]+);/g)]
  if (declarations.length !== (body.match(/UPROPERTY\(/g)||[]).length) throw Error('Unparsed Eye UPROPERTY: '+structName)
  for (const [,meta,type,field,initial] of declarations) {
    const value = key => meta.match(new RegExp(key+'\\s*=\\s*"([^"]*)"'))?.[1]
    if (!value('DisplayName') || !eyePurposes[field]) throw Error('Missing Eye parameter annotation: '+field)
    parsedEyeFields.add(field)
    const declaredRange = [value('ClampMin'),value('ClampMax')].some(Boolean)
      ? '['+(value('ClampMin')??'未声明')+', '+(value('ClampMax')??'未声明')+']' : '见 Validate / 类型约束'
    generated += '| '+[structName+'.'+field,value('DisplayName'),type,initial.trim(),declaredRange,value('EditCondition')??'—',eyePurposes[field]].map(esc).join(' | ')+' |\n'
  }
}
if (parsedEyeFields.size !== Object.keys(eyePurposes).length) throw Error('Stale Eye parameter annotation')
const faceFields=json(faceContractPath).fields
const faceBody=read(faceHeaderPath).match(/struct NPRRUNTIME_API FNPRFaceParameters\s*\{([\s\S]*?)\n\};/)?.[1] ?? ''
const faceDeclarations=[...faceBody.matchAll(/UPROPERTY\(([\s\S]*?)\)\s*([\w:<>]+)\s+(\w+)\s*=\s*([^;]+);/g)]
if(faceDeclarations.length!==faceFields.length || faceDeclarations.length!==(faceBody.match(/UPROPERTY\(/g)||[]).length) {
  throw Error('Face 参数声明与契约字段数不同')
}
const faceDescriptions=new Map(faceFields.map(field=>[field.name,field]))
generated+='\n## Face 强类型设置\n\nFace 参数可在 Style Profile 中保存和继承，并在当前角色材质槽做局部覆盖。已验证范围和待接通的参数见 [Face 验收状态](../reference/face-validation.md)。\n\n| 字段 | 中文名称 | 单位 | 默认值 | 硬域 | 建议 | 启用条件 | 说明 |\n| --- | --- | --- | --- | --- | --- | --- | --- |\n'
for(const [,meta,type,name,initial] of faceDeclarations) {
  const field=faceDescriptions.get(name)
  const value=key=>meta.match(new RegExp(key+'\\s*=\\s*"([^"]*)"'))?.[1]??null
  if(!field?.meaning || !field.unit || !field.recommended || field.type!==type || field.initial!==initial.trim()
    || field.label!==value('DisplayName') || field.edit!==value('EditCondition')) {
    throw Error('Face 参数契约需要同步 '+name)
  }
  if(field.range && ['float','int32'].includes(type)
    && (value('ClampMin')!==String(field.range[0]) || value('ClampMax')!==String(field.range[1]))) {
    throw Error('Face 声明硬域与契约不同 '+name)
  }
  generated+='| '+[code(name),field.label,field.unit,code(field.initial),field.range?.join('–')??'见资源或类型',
    field.recommended,field.edit??'—',field.meaning].map(esc).join(' | ')+' |\n'
}

generated+='\n## S58 候选映射\n\n实现与验证按参数分别记录。Toon Light 已接入五个 Generic 参数，其他专用能力仍保留原状态，见 [Toon Light](../features/toon-shading.md)。`Exact` 只用于列出的条件和范围，`Approximate` 表示近似对应，`Unsupported` 表示当前接口不支持；`Partial` 仅表示限定条件已验证。原始条件保留在最后一列供开发核对。\n\n| 语义 ID | 中文说明 | 目标 | 对应程度 / 范围 | 实现 / 验证 | 原始条件 |\n| --- | --- | --- | --- | --- | --- |\n'
if(Object.keys(mappingNotes).length!==contract.backends.S58.mappingEntries.length || contract.backends.S58.mappingEntries.some(m=>!mappingNotes[m.semanticId])) throw Error('Chinese mapping annotations must cover every S58 mapping entry')
for(const m of contract.backends.S58.mappingEntries) {
  const quality=qualityNames[m.level]??m.level
  const scope=scopeNames[m.scope]??m.scope
  const implementation=implementationNames[m.implementation]??m.implementation
  const validation=implementationNames[m.renderValidation]??m.renderValidation
  generated+='| '+[code(m.semanticId),mappingNotes[m.semanticId],m.target??'无',`${quality} / ${scope} (${m.level} / ${m.scope})`,`${implementation} / ${validation} (${m.implementation} / ${m.renderValidation})`,m.condition].map(esc).join(' | ')+' |\n'
}
generated+='\n## 来源指纹\n\n构建检查覆盖以下文本源；改变后需重新生成并人工审查相关说明。不能证明 .uasset 与脚本一致。\n\n| 来源 | SHA256（UTF8 LF） |\n| --- | --- |\n'
const assetPath = p => /\.(json|png|jpe?g|svg|csv|npz|zip|pdf)$/i.test(p) ? p : p+'.txt'
// The five standalone originals live in Documentation. These are their website reading views.
const documentationPages = [
 ['Documentation/项目架构设计.md', 'docs/architecture/项目架构设计.md'],
 ['Documentation/项目开发说明与约束.md', 'docs/developer/项目开发说明与约束.md'],
 ['Documentation/NPR调制插件使用说明.md', 'docs/guides/NPR调制插件使用说明.md'],
 ['Documentation/outline_introduction.md', 'docs/outline/outline_introduction.md'],
 ['Documentation/rim_light_introduction.md', 'docs/rim/rim_light_introduction.md'],
 ['Documentation/Editor/NPRWorkspace.md', 'docs/guides/npr-workspace.md'],
 ['Documentation/Research/ToonGPU/Report.md', 'docs/research/toon-bsdf-gpu.md'],
 ['Documentation/Research/ToonLive/Report.md', 'docs/research/toon-live.md'],
 ['Documentation/Research/ToonLive/MathReview.md', 'docs/research/toon-math-review.md'],
 ['Documentation/Research/ToonLive/SourceMechanism.md', 'docs/research/toon-profile-mechanism.md'],
 ['Documentation/Research/ToonLive/AdapterPlan.md', 'docs/research/toon-adapter-plan.md'],
 ['Documentation/ToonLight/使用说明与实现.md', 'docs/features/toon-shading.md'],
 ['Documentation/ToonLight/ValidationReport.md', 'docs/reference/toon-validation.md'],
 ['Documentation/MatCap/使用说明与实现.md', 'docs/features/matcap.md'],
 ['Documentation/MatCap/Validation.md', 'docs/reference/matcap-validation.md'],
 ['Documentation/MatCap/Research/Phase1.md', 'docs/research/matcap-phase1.md'],
 ['Documentation/MatCap/MaterialFunction.md', 'docs/features/matcap-material-function.md'],
 ['Documentation/Eye/Implementation.md', 'docs/features/eye.md'],
 ['Documentation/Hair/Texture.md', 'docs/features/hair-texture.md'],
 ['Documentation/Hair/KajiyaKay.md', 'docs/features/hair-kajiya-kay.md'],
 ['Documentation/Hair/Marschner.md', 'docs/features/hair-marschner.md'],
 ['Documentation/Hair/YanFur.md', 'docs/features/hair-yan-fur.md'],
 ['Documentation/Hair/Integration.md', 'docs/features/hair-integration.md'],
 ['Documentation/Face/Implementation.md', 'docs/features/face.md'],
 ['Documentation/Face/Acceptance.md', 'docs/reference/face-validation.md'],
 ['Documentation/Face/WorkLog-2026-12-10.md', 'docs/reference/face-worklog.md'],
 ['Documentation/Face/DevValidation-2026-12-11.md', 'docs/features/face-validation-gallery.md'],
 ['Documentation/Eye/EyeParameters.v1.md', 'docs/developer/eye-parameters.md'],
 ['Documentation/Eye/Validation/OpticsProbe.md', 'docs/reference/eye-optics.md'],
 ['Documentation/Eye/Validation/Demo.md', 'docs/reference/eye-demo.md'],
 ['Documentation/Eye/Validation/Integration.md', 'docs/reference/eye-integration.md']
]
const toPosix = p => p.split(path.sep).join('/')
const localLinks = /\]\(([^\s)]+)(?:\s+"[^"]*")?\)/g
function websiteLink(url, source, page) {
 if (/^(https?:|mailto:|#|\/\/)/.test(url)) return url
 const [,pathname,suffix] = url.match(/^([^#?]*)(.*)$/)
 const absolute = path.resolve(root, path.dirname(source), decodeURIComponent(pathname))
 const projectPath = toPosix(path.relative(root, absolute))
 if (!fs.existsSync(absolute) || !fs.statSync(absolute).isFile()) throw Error(`${source}: Missing local file ${url}`)
 const view = documentationPages.find(([original]) => original === projectPath)
 if (view) return toPosix(path.relative(path.dirname(path.join(root,page)),path.join(root,view[1])))+suffix
 if (projectPath.startsWith('Documentation/') || sourcePaths.includes(projectPath)) return '/generated/source/'+assetPath(projectPath)+suffix
 if (projectPath.startsWith('docs/public/')) return '/'+projectPath.slice('docs/public/'.length)+suffix
 if (projectPath.startsWith('docs/')) return toPosix(path.relative(path.dirname(path.join(root,page)),absolute))+suffix
 throw Error(`${source}: Website link needs an explicit offline source mapping: ${url}`)
}
for (const [source,page] of documentationPages) {
 const body = read(source).replace(localLinks, (match,url) => match.replace(url,websiteLink(url,source,page)))
 const content = `<!-- Generated from ${source}. Edit the original, then run npm run docs:generate. -->\n\n`+body
 if (process.argv[2] === 'generate') write(page,content)
 else if (!fs.existsSync(path.join(root,page)) || read(page) !== content) throw Error(`网页阅读版过期：先维护 ${source}，再运行 npm run docs:generate 同步 ${page}。`)
}
for(const p of sourcePaths) generated+=`| [${esc(p)}](/generated/source/${assetPath(p)}) | ${hash(p)} |\n`
const surfaceContract=json('Documentation/Surface/SurfaceContract.v1.json')
const surfaceNames={NPR_BaseColor:'基础颜色倍率',NPR_BaseColorTexture:'基础颜色纹理',NPR_NormalTexture:'切线法线纹理',NPR_NormalStrength:'法线强度',NPR_EmissiveColor:'原有自发光颜色',NPR_EmissiveTexture:'原有自发光纹理',NPR_EmissiveScale:'原有自发光强度',NPR_Roughness:'原生粗糙度',NPR_Metallic:'原生金属度',NPR_Specular:'原生镜面反射',NPR_AdditionalEmissiveColor:'附加自发光颜色',NPR_AdditionalEmissiveScale:'附加自发光强度'}
const surfaceRules={NPR_BaseColor:'RGB 乘基础纹理；Alpha 不参与。',NPR_BaseColorTexture:'UV0 颜色纹理；角色原贴图需显式指定，不自动转换原材质图。',NPR_NormalTexture:'平坦切线法线与解码法线插值后归一化；法线贴图压缩，关闭 sRGB。',NPR_NormalStrength:'0 使用平坦法线，1 使用贴图；Rim 保持原有顶点法线默认输入。',NPR_EmissiveColor:'有限非负线性 HDR RGB，Alpha 不参与。',NPR_EmissiveTexture:'纹理 RGB 乘颜色与强度，保留原有自发光贡献。',NPR_EmissiveScale:'有限非负倍率，0 有效；独立于 Rim。',NPR_Roughness:'原生粗糙度，不等于角域高光语义参数。',NPR_Metallic:'UE 原生金属度。',NPR_Specular:'UE 原生镜面反射系数，不代表风格化高光模块已完成。',NPR_AdditionalEmissiveColor:'独立附加贡献与扩展接口，不代表 MatCap 已实现。',NPR_AdditionalEmissiveScale:'附加颜色乘此强度后相加；不写 Rim 或原有自发光参数。'}
if(surfaceContract.parameters.length!==Object.keys(surfaceNames).length || surfaceContract.parameters.length!==Object.keys(surfaceRules).length || surfaceContract.parameters.some(p=>!surfaceNames[p.name]||!surfaceRules[p.name])) throw Error('Chinese Surface annotations must cover every backend input')
generated+='\n## Surface Backend 输入\n\n这些是 [Surface Master](../features/surface-material.md) 的材质参数，不是新增的统一语义 ID。Rim 四项仍使用上面的稳定语义与原有 Mapping。颜色为线性 RGB，Alpha 忽略；数值要求有限，原生 MID 写入需调用方按契约检查。纹理使用 UV0。\n\n| 材质参数 / 中文用途 | 所属效果 | 类型 / 单位 | 默认值 | 硬域 | 推荐范围 | 计算约定 |\n| --- | --- | --- | --- | --- | --- | --- |\n'
for(const p of surfaceContract.parameters) generated+='| '+[code(p.name)+' / '+surfaceNames[p.name],p.owner,({scalar:'标量',vector:'RGB 向量',texture:'纹理'}[p.type])+' / '+p.unit,JSON.stringify(p.default),typeof p.hardDomain==='string'?(p.name==='NPR_NormalTexture'?'非虚拟纹理；Normalmap 压缩；sRGB=false':'非虚拟 Texture2D；Color 采样'):JSON.stringify(p.hardDomain),JSON.stringify(p.recommendedRange),surfaceRules[p.name]].map(esc).join(' | ')+' |\n'
const target='docs/principled/parameters.md'
if(process.argv[2]==='generate') write(target,generated)
else if(!fs.existsSync(path.join(root,target)) || read(target)!==generated) throw Error('参数页或源码指纹过期：运行 npm run docs:generate，人工审查映射/状态/说明后再构建。')

// Recreate a small set of original evidence/source files for offline static hosting.
const resources=[...sourcePaths,
 ...files(path.join(root,'Documentation/Face')).map(p=>toPosix(path.relative(root,p))),
 'Documentation/Eye/Validation/OpticsProbe/Readback.json',
 'Documentation/Eye/Validation/OpticsProbe/Comparison.png',
 'Documentation/Eye/Validation/Demo/EyeDemoReadback.json',
 'Documentation/Eye/Validation/Demo/GeometryComparison.png',
 'Documentation/Eye/Validation/Integration/Automation.json',
 'Documentation/Eye/Validation/Integration/Workspace.png',
 ...files(path.join(root,'Documentation/ToonLight')).map(p=>toPosix(path.relative(root,p))),
 ...files(path.join(root,'Documentation/MatCap')).map(p=>toPosix(path.relative(root,p))),
 ...files(path.join(root,'Documentation/Hair')).map(p=>toPosix(path.relative(root,p))),
 ...files(path.join(root,'Documentation/Research')).map(p=>toPosix(path.relative(root,p))),
 'Documentation/HistoryArchive.json',
 'Documentation/Surface/Implementation.md',
 'Documentation/Surface/ImplementationValidation.json',
 'Documentation/Surface/AssetCreation.json',
 'Documentation/Surface/AssetAudit.json',
 'Documentation/Surface/Validation/GpuMetrics.json',
 'Documentation/Surface/RimRegression/ImageMetrics.json',
 'Documentation/Surface/Validation/SurfaceBase.png',
 'Documentation/Surface/Validation/SurfaceRim.png',
 'Documentation/Surface/Validation/SurfaceScreenOutline.png',
 'Documentation/Surface/Validation/SurfaceHullOutline.png',
 'Documentation/Surface/Validation/ToonBase.png',
 'Documentation/Surface/Validation/ToonRim.png',
 'Documentation/RimLight/Materials.md',
 'Documentation/RimLight/MaterialCreation.json',
 'Documentation/RimLight/ParameterHandoff.md',
 'Documentation/RimLight/RuntimeBinding.md',
 'Documentation/RimLight/EditorWorkflow.md',
 'Documentation/RimLight/OriginalSurface-2026-10-26.md',
 ...(fs.existsSync(path.join(root,'Documentation/RimLight/OriginalSurface-2026-10-26'))?files(path.join(root,'Documentation/RimLight/OriginalSurface-2026-10-26')).map(p=>toPosix(path.relative(root,p))):[]),
 'Documentation/Editor/NPRWorkspace.md',
 'Documentation/Editor/WorkspaceValidation.json',
 'Documentation/RimLight/Integration-2026-10-26.md',
 ...files(path.join(root,'Documentation/RimLight/Integration-2026-10-26')).map(p=>toPosix(path.relative(root,p))),
 ...(fs.existsSync(path.join(root,'Documentation/Editor/WorkspaceEvidence'))?files(path.join(root,'Documentation/Editor/WorkspaceEvidence')).map(p=>toPosix(path.relative(root,p))):[]),
 'Documentation/RimLight/ContractValidation.json',
 'Documentation/RimLight/ParameterExposureValidation.json',
 'Documentation/RimLight/ImplementationValidation.json',
 'Documentation/RimLight/BindingValidation/ImageMetrics.json',
 'Documentation/RimLight/BindingValidation/ImageReview.json',
 'Documentation/RimLight/BindingValidation/PythonReadback.json',
 'Documentation/RimLight/BindingValidation/Wide25.png',
 'Documentation/RimLight/BindingValidation/Red25.png',
 'Documentation/Outline/MaterialSlotUI.md',
 'Documentation/Outline/MaterialSlotUI/Validation.json',
 'Documentation/Outline/MaterialSlotUI/Readbacks.json',
 'Documentation/Outline/MaterialSlotUI/IsolatedCloth.png',
 'Documentation/Outline/MaterialSlotUI/FullCharacter.png',
 'Documentation/Outline/MaterialSlotUI/NPRModulation-Outline-UE5.8.3.jpg',
 'Documentation/Outline/Guide/01-overview.png', 'Documentation/Outline/Guide/README.md',
 'Documentation/Outline/Temporal/Validation/Candidate1/Screen_Static100/000/Original.png',
 'Documentation/Outline/Temporal/Validation/Candidate1/Screen_Static100/000/Outline.png',
 'Documentation/Outline/WidthLayers/Implementation.json',
 'Documentation/Outline/Temporal/Acceptance.json', 'Documentation/Outline/Temporal/TemporalMetrics.json']
for(const p of resources) {
 const dest=path.join(root,'docs/public/generated/source',assetPath(p))
 fs.mkdirSync(path.dirname(dest),{recursive:true}); fs.copyFileSync(path.join(root,p),dest)
}
function files(dir) { return fs.readdirSync(dir,{withFileTypes:true}).flatMap(e=>e.name==='node_modules'||e.name==='public'||e.name==='.vitepress'?[]:e.isDirectory()?files(path.join(dir,e.name)):[path.join(dir,e.name)]) }
const docs=files(path.join(root,'docs')).filter(p=>p.endsWith('.md'))
const errors=[]
for(const file of docs) {
 const text=fs.readFileSync(file,'utf8')
 for(const [,url] of text.matchAll(/\]\(([^\s)]+)(?:\s+"[^"]*")?\)/g)) {
  if(/^(https?:|mailto:|#)/.test(url)) continue
  const clean=decodeURIComponent(url.split('#')[0])
  const candidates=clean.startsWith('/generated/')?[path.join(root,'docs/public',clean)]:clean.startsWith('/')?[path.join(root,'docs',clean),path.join(root,'docs/public',clean.slice(1))]:[path.resolve(path.dirname(file),clean)]
  const targets=candidates.flatMap(dest=>[dest,dest+'.md',path.join(dest,'index.md')])
  if(!targets.some(p=>fs.existsSync(p)&&fs.statSync(p).isFile())) errors.push(path.relative(root,file)+': '+url)
 }
}
const statuses=json('docs/feature-status.json')
for(const item of statuses) {
 if(!['已实现并验证','已实现但待验证','开发中','规划中'].includes(item.status)) errors.push('Unknown status '+item.id)
 if(!read('docs/'+item.page).includes(item.status)) errors.push('Status missing in '+item.page)
 for(const p of item.evidence) if(!fs.existsSync(path.join(root,p))) errors.push('Missing evidence '+p)
}
if(errors.length) throw Error(errors.join('\n'))
console.log(`Docs ${process.argv[2]} PASS: ${documentationPages.length} Documentation originals / synchronized web views, ${contract.parameterDefinitions.length} semantic parameters, ${outlineRows().length} outline fields, ${docs.length} pages, ${statuses.length} status entries; local file links checked. No UE rendering validation.`)
