"""Compact UE audit output while retaining parameter records, input slots and output indices."""
import re
from pathlib import Path
import sys

FIELDS = set("""
AttributeSetTypes DefaultLayers BasePropertyOverrides StaticParametersRuntime Parent
ScalarParameterValues VectorParameterValues TextureParameterValues StaticParameters
ShadingModels ShadingModel BlendMode MaterialDomain bTangentSpaceNormal TwoSided OpacityMaskClipValue
ParameterName DefaultValue SliderMin SliderMax Group Texture SamplerType SamplerSource MipValueMode
ConstCoordinate CoordinateIndex UTiling VTiling MaterialFunction FunctionInputs FunctionOutputs
InputName OutputName PreviewValue bUsePreviewValueAsDefault Name Declaration R G B A
TransformSourceType TransformType ConstA ConstB ConstAlpha ConstBase ConstExponent Constant R G B Size
Code ConstMin ConstMax ConstValue ConstMipValue Curve Atlas PixelNormalWS InputType SceneTextureId
bClampResult bOverrideDefault StaticSwitchParameterValues LightIndex Index Desc
""".split())


def compact(source):
    content = source.read_text(encoding='utf-8-sig')
    for obj in re.split(r'(?m)^OBJECT ', content)[1:]:
        signature, _, payload = obj.partition('\n')
        if signature.endswith(' CLASS MaterialExpressionComment'):
            continue
        yield signature
        for line in payload.splitlines():
            key, _, value = line.partition('=')
            if line.startswith(('ROOT_OUTPUT ', 'INPUT ')) or key in FIELDS and value:
                yield '  ' + line


def main():
    source, output = map(Path, sys.argv[1:])
    output.mkdir(parents=True, exist_ok=True)
    for name in ('M_Common_Face', 'MI_Chen_Face', 'MI_Chen_Face_Inst', 'MI_Chen_Face_Inst1', 'MI_Hair_Shadow', 'Layers'):
        lines = list(compact(source / (name + '.txt')))
        if name in ('MI_Chen_Face', 'MI_Chen_Face_Inst', 'MI_Chen_Face_Inst1'):
            stop = next(i for i, line in enumerate(lines) if line.endswith(' CLASS Material'))
            lines = lines[:stop]
        (output / (name + '.txt')).write_text('\n'.join(lines) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()

