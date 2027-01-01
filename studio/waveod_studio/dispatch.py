# Author: Matt Lalumiere
"""{id, name, args} to an operation of webapp.Api and back to {id, ok, result | message, code}: the shape shared by
the remote service (remote/server.py) and the phone apps' bridge. The caller says what may run."""
from waveod_studio.api.errors import error_code
from waveod_studio.i18n import tr


def refused(mid, code, message):
    return dict(id=mid, ok=False, code=code, message=str(message))


def dispatch(api, msg, allowed):
    """the reply to one call. `allowed(name, args)` decides; a private name never runs whatever it says."""
    mid, name, args = msg.get('id'), msg.get('name'), msg.get('args', [])
    if not isinstance(name, str) or not isinstance(args, list):
        return refused(mid, 'error', tr('py.remote_bad_call'))
    if name.startswith('_') or not allowed(name, args):
        return refused(mid, 'remote.not_allowed', tr('py.remote_not_allowed'))
    fn = getattr(api, name, None)
    if not callable(fn):
        return refused(mid, 'remote.not_allowed', tr('py.remote_not_allowed'))
    try:
        return dict(id=mid, ok=True, result=fn(*args))
    except Exception as e:                  # noqa: BLE001 - told to the caller
        return refused(mid, error_code(e), str(e) or e.__class__.__name__)
