"""Export original 8-bit texture sources to Saved only."""
import json
from pathlib import Path

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
out = project / 'Saved/HairResearch/Source'
out.mkdir(parents=True, exist_ok=True)
report = {}
root = '/Game/EndfieldRender/Character/'
textures = [root + 'Qianyu/Tex/T_actor_chen_hair_01_' + x for x in ('D', 'HN', 'P', 'ST')]
textures += [root + 'Common/Tex/' + x for x in ('MatCap/HairG', 'MatCap/hair_s',
             'T_actor_common_hairst_01_ST', 'T_actor_common_hairline_03_M')]
for path in textures:
    obj = u.load_asset(path)
    assert obj, path
    task = u.AssetExportTask()
    task.object, task.automated, task.prompt = obj, True, False
    # UE selects the exporter after checking the source format.
    task.filename = str(out / (obj.get_name() + '.png'))
    report[path] = {'success': u.Exporter.run_asset_export_task(task), 'file': Path(task.filename).name,
                    'errors': list(task.errors)}
    (out / 'Exports.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
