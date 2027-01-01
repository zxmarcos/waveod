# Author: Matt Lalumiere
"""The API's errors: a stable code beside the message in the user's language.

The code is the message's key in the catalog ('py.pedal_disconnected'), which i18n.tr keeps on the text it returns,
so RuntimeError(tr(key)) already has one. A message put together from parts loses it: raise ApiError then.
"""


class ApiError(RuntimeError):
    def __init__(self, code, message):
        super().__init__(message)
        self.code = code


def error_code(exc):
    """the code of an exception an operation raised; 'error' when it has none"""
    code = getattr(exc, 'code', None)
    if isinstance(code, str):
        return code
    first = exc.args[0] if getattr(exc, 'args', None) else None
    return getattr(first, 'key', 'error')
