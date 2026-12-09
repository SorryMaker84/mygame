"""生成相邻两关的文本变化。只读已生成的答案，绝不覆盖作业。"""
from pathlib import Path
import argparse
import difflib

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('stage', type=int, choices=range(2, 16))
args = parser.parse_args()
base = Path(__file__).resolve().parents[1] / 'Saved/Workshop'


def files(stage):
    folder = base / f'{stage:02}' / 'RuneVault'
    if not (folder / 'RuneVault.uproject').exists():
        parser.error(f'先在仓库根目录执行 py -3 Workshop/build.py {stage}')
    result = {}
    for area in ['Config', 'Source', 'Content/Data']:
        for path in sorted((folder / area).rglob('*')):
            if path.is_file() and path.suffix in {'.ini', '.cs', '.cpp', '.h', '.csv'}:
                result[path.relative_to(folder).as_posix()] = path.read_text('utf-8-sig').splitlines()
    return result


n = args.stage
old, new = files(n-1), files(n)
if n == 9:
    print('新增美术目录 Content/Characters。二进制资源请在编辑器中查看。')
for key in sorted(old.keys() | new.keys()):
    for line in difflib.unified_diff(old.get(key, []), new.get(key, []),
                                     f'{n-1:02}/{key}', f'{n:02}/{key}', lineterm=''):
        print(line)
