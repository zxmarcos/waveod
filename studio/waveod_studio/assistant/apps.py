# Author: Matt Lalumiere
"""The assistant apps on this computer that can start the MCP server (mcp.py): Claude Code and the Claude desktop app.
Each keeps its list of servers in a settings file of its own; this adds or removes waveod Studio's entry there, and
only when the person asks."""
import json
import os
import shutil
import subprocess
import sys

NAME = 'waveod-studio'


class AppError(RuntimeError):
    pass


def server():
    """how an assistant app starts the MCP server: dict(command, args, env)"""
    python = sys.executable.replace('\\', '/')
    if getattr(sys, 'frozen', False):
        return dict(command=python, args=['mcp'], env={})
    # from the sources: found whatever folder the app starts it in, installed or not
    src = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    return dict(command=python, args=['-m', 'waveod_studio', 'mcp'], env=dict(PYTHONPATH=src.replace('\\', '/')))


def command_line():
    s = server()
    return ' '.join(['"%s"' % s['command']] + s['args'])


def _desktop_file():
    if sys.platform == 'darwin':
        base = os.path.expanduser('~/Library/Application Support')
    else:
        base = os.environ.get('APPDATA', os.path.expanduser('~'))
    return os.path.join(base, 'Claude', 'claude_desktop_config.json')


def _code_file():
    return os.path.join(os.path.expanduser('~'), '.claude.json')


def _code_cli():
    """the `claude` command; an app opened from the desktop may not have it on its PATH"""
    found = shutil.which('claude')
    if found:
        return found
    for p in ('~/.local/bin/claude', '~/.local/bin/claude.exe', '/opt/homebrew/bin/claude', '/usr/local/bin/claude'):
        p = os.path.expanduser(p)
        if os.path.isfile(p):
            return p
    return None


def _read(path):
    """a settings file's object, {} when there is none yet; None when it cannot be understood"""
    try:
        with open(path, encoding='utf-8') as f:
            d = json.load(f)
    except FileNotFoundError:
        return {}
    except (OSError, ValueError):
        return None
    return d if isinstance(d, dict) and isinstance(d.get('mcpServers', {}), dict) else None


def status():
    """[dict(id: 'code'|'desktop', found: the app is on this computer, added: it lists waveod Studio, current: with
    this Studio's way of starting)]"""
    want = server()
    out = []
    for id_, path, found in (('code', _code_file(), _code_cli() is not None),
                             ('desktop', _desktop_file(), os.path.isdir(os.path.dirname(_desktop_file())))):
        entry = (_read(path) or {}).get('mcpServers', {}).get(NAME)
        current = isinstance(entry, dict) and entry.get('command') == want['command'] and entry.get('args') == want['args']
        out.append(dict(id=id_, found=found, added=entry is not None, current=current))
    return out


def set_added(app, on):
    """add waveod Studio to `app`'s servers, or take it out"""
    if app == 'code':
        _code(on)
    elif app == 'desktop':
        _desktop(on)
    else:
        raise AppError(app)


def _run(args):
    try:
        r = subprocess.run(args, capture_output=True, text=True, timeout=60, cwd=os.path.expanduser('~'),
                           creationflags=getattr(subprocess, 'CREATE_NO_WINDOW', 0))
    except (OSError, subprocess.TimeoutExpired) as e:
        raise AppError(str(e)) from None
    return r.returncode, (r.stderr or r.stdout).strip()[:300]


def _code(on):
    cli = _code_cli()
    if not cli:
        raise AppError('claude')
    listed = NAME in (_read(_code_file()) or {}).get('mcpServers', {})
    if listed:                                              # `add` refuses a name that is there
        code, said = _run([cli, 'mcp', 'remove', '--scope', 'user', NAME])
        if code:
            raise AppError(said)
    if on:
        s = server()
        code, said = _run([cli, 'mcp', 'add-json', '--scope', 'user', NAME, json.dumps(dict(s, type='stdio'))])
        if code:
            raise AppError(said)


def _desktop(on):
    path = _desktop_file()
    d = _read(path)
    if d is None:                                           # never written over what cannot be read
        raise AppError(path)
    servers = dict(d.get('mcpServers', {}))
    if on:
        servers[NAME] = server()
    elif NAME in servers:
        del servers[NAME]
    else:
        return
    try:
        if os.path.exists(path):
            shutil.copy2(path, path + '.waveod-bak')
        tmp = path + '.waveod-tmp'
        with open(tmp, 'w', encoding='utf-8') as f:
            json.dump(dict(d, mcpServers=servers), f, indent=2, ensure_ascii=False)
        os.replace(tmp, path)
    except OSError as e:
        raise AppError(str(e)) from None
