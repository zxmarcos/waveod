# Author: Matt Lalumiere
#!/usr/bin/env python3
"""The models and runtimes Studio's local setup may download, pinned: studio/waveod_studio/assistant/local.json.
Reads Hugging Face and GitHub; run it to move to newer releases, then review the diff.  python tools/gen_local_models.py"""
import json
import os
import urllib.request

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'studio', 'waveod_studio',
                   'assistant', 'local.json')
# id, size class, memory it needs (GB), (MLX repository), (GGUF repository, file)
MODELS = [
    ('qwen3.5-4b', 'Qwen 3.5 4B', 8, 'mlx-community/Qwen3.5-4B-MLX-4bit', ('unsloth/Qwen3.5-4B-GGUF', 'Qwen3.5-4B-Q4_K_M.gguf')),
    ('qwen3.5-9b', 'Qwen 3.5 9B', 16, 'mlx-community/Qwen3.5-9B-MLX-4bit', ('unsloth/Qwen3.5-9B-GGUF', 'Qwen3.5-9B-Q4_K_M.gguf')),
    ('qwen3.8-27b', 'Qwen 3.8 27B', 32, 'mlx-community/Qwen3.8-27B-4bit', ('ggml-org/Qwen3.8-27B-GGUF', None)),
]
MLX_LM = '0.32.2'
UV = ('astral-sh/uv', None, {'darwin-arm64': 'uv-aarch64-apple-darwin.tar.gz'})
LLAMA = ('ggml-org/llama.cpp', {'win32-x64': 'llama-{tag}-bin-win-cpu-x64.zip'})


def get(url):
    req = urllib.request.Request(url, headers={'user-agent': 'waveod-studio-build'})
    with urllib.request.urlopen(req, timeout=60) as r:
        return json.load(r)


def repo(name, only=None):
    d = get('https://huggingface.co/api/models/%s?blobs=true' % name)
    files = []
    for f in d['siblings']:
        n = f['rfilename']
        if only is not None:
            if n != only:
                continue
        elif n.startswith('.') or n.lower().endswith(('.md', '.png', '.jpg', '.gitattributes')):
            continue
        lfs = f.get('lfs')
        files.append(dict(name=n, size=f['size'], **({'sha256': lfs['sha256']} if lfs else {'git': f['blobId']})))
    assert files and not d.get('gated'), name
    return dict(repo=name, revision=d['sha'], licence=(d.get('cardData') or {}).get('license'), files=files)


def release(name, asset_names, tag=None):
    d = get('https://api.github.com/repos/%s/releases/%s' % (name, 'tags/' + tag if tag else 'latest'))
    out = dict(version=d['tag_name'], assets={})
    for key, pattern in asset_names.items():
        a = next(a for a in d['assets'] if a['name'] == pattern.format(tag=d['tag_name']))
        out['assets'][key] = dict(url=a['browser_download_url'], size=a['size'], sha256=a['digest'].split(':')[1])
    return out


def main():
    models = []
    for id_, name, ram, mlx, (gguf, file) in MODELS:
        if file is None:
            names = [f['rfilename'] for f in get('https://huggingface.co/api/models/' + gguf)['siblings']]
            file = next(n for n in sorted(names) if n.endswith('Q4_K_M.gguf') and 'mmproj' not in n)
        models.append(dict(id=id_, name=name, ram=ram, mlx=repo(mlx), gguf=repo(gguf, file)))
        print(id_, {k: round(sum(f['size'] for f in models[-1][k]['files']) / 1e9, 2) for k in ('mlx', 'gguf')})
    tags = [r['tag_name'] for r in get('https://api.github.com/repos/%s/releases?per_page=10' % LLAMA[0])]
    llama = release(LLAMA[0], LLAMA[1], next(t for t in tags if t.startswith('b')))
    data = dict(mlx_lm=MLX_LM, uv=release(UV[0], UV[2]), llama=llama, models=models)
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=1)
        f.write('\n')
    print('uv', data['uv']['version'], 'llama.cpp', llama['version'])


if __name__ == '__main__':
    main()
