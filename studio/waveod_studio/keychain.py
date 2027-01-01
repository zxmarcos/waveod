# Author: Matt Lalumiere
"""Keys and sign-in tokens in the computer's own keychain, nowhere else (spec 006 FR-001): macOS Keychain, Windows
Credential Manager, both through ctypes (no dependency, no secret on a command line). get / put / delete by name."""
import ctypes
import sys

from waveod_studio.i18n import tr

SERVICE = 'waveod Studio'
WIN_BLOB = 2400                             # CredWrite takes 2560 bytes at most: longer secrets are split


class KeychainError(RuntimeError):
    pass


class Mac:
    NOT_FOUND = -25300

    def __init__(self):
        self.sec = ctypes.CDLL('/System/Library/Frameworks/Security.framework/Security')
        self.cf = ctypes.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
        u32, ptr = ctypes.c_uint32, ctypes.c_void_p
        self.sec.SecKeychainFindGenericPassword.argtypes = [ptr, u32, ctypes.c_char_p, u32, ctypes.c_char_p,
                                                            ctypes.POINTER(u32), ctypes.POINTER(ptr),
                                                            ctypes.POINTER(ptr)]
        self.sec.SecKeychainAddGenericPassword.argtypes = [ptr, u32, ctypes.c_char_p, u32, ctypes.c_char_p, u32,
                                                           ctypes.c_char_p, ctypes.POINTER(ptr)]
        self.sec.SecKeychainItemFreeContent.argtypes = [ptr, ptr]
        self.sec.SecKeychainItemDelete.argtypes = [ptr]
        self.cf.CFRelease.argtypes = [ptr]

    def _find(self, name):
        s, n = SERVICE.encode(), name.encode()
        size, data, item = ctypes.c_uint32(), ctypes.c_void_p(), ctypes.c_void_p()
        err = self.sec.SecKeychainFindGenericPassword(None, len(s), s, len(n), n, ctypes.byref(size),
                                                      ctypes.byref(data), ctypes.byref(item))
        if err == self.NOT_FOUND:
            return None, None
        if err:
            raise KeychainError(tr('py.keychain', error=err))
        value = ctypes.string_at(data, size.value)
        self.sec.SecKeychainItemFreeContent(None, data)
        return value, item

    def get(self, name):
        value, item = self._find(name)
        if item:
            self.cf.CFRelease(item)
        return None if value is None else value.decode('utf-8')

    def put(self, name, value):
        self.delete(name)
        s, n, v = SERVICE.encode(), name.encode(), value.encode('utf-8')
        err = self.sec.SecKeychainAddGenericPassword(None, len(s), s, len(n), n, len(v), v, None)
        if err:
            raise KeychainError(tr('py.keychain', error=err))

    def delete(self, name):
        _value, item = self._find(name)
        if item:
            err = self.sec.SecKeychainItemDelete(item)
            self.cf.CFRelease(item)
            if err:
                raise KeychainError(tr('py.keychain', error=err))


class Windows:
    def __init__(self):
        from ctypes import wintypes as w

        class CREDENTIAL(ctypes.Structure):
            _fields_ = [('Flags', w.DWORD), ('Type', w.DWORD), ('TargetName', w.LPWSTR), ('Comment', w.LPWSTR),
                        ('LastWritten', w.FILETIME), ('CredentialBlobSize', w.DWORD),
                        ('CredentialBlob', ctypes.POINTER(ctypes.c_char)), ('Persist', w.DWORD),
                        ('AttributeCount', w.DWORD), ('Attributes', ctypes.c_void_p), ('TargetAlias', w.LPWSTR),
                        ('UserName', w.LPWSTR)]
        self.C = CREDENTIAL
        self.api = ctypes.WinDLL('advapi32', use_last_error=True)
        self.api.CredReadW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, ctypes.POINTER(ctypes.POINTER(CREDENTIAL))]
        self.api.CredWriteW.argtypes = [ctypes.POINTER(CREDENTIAL), w.DWORD]
        self.api.CredDeleteW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD]
        self.api.CredFree.argtypes = [ctypes.c_void_p]

    @staticmethod
    def _target(name, i):
        return '%s/%s/%d' % (SERVICE, name, i)

    def _read(self, target):
        p = ctypes.POINTER(self.C)()
        if not self.api.CredReadW(target, 1, 0, ctypes.byref(p)):           # 1 = CRED_TYPE_GENERIC
            return None
        try:
            return ctypes.string_at(p.contents.CredentialBlob, p.contents.CredentialBlobSize)
        finally:
            self.api.CredFree(p)

    def get(self, name):
        parts, i = [], 0
        while (part := self._read(self._target(name, i))) is not None:
            parts.append(part)
            i += 1
        return b''.join(parts).decode('utf-8') if parts else None

    def put(self, name, value):
        self.delete(name)
        data = value.encode('utf-8')
        for i, at in enumerate(range(0, len(data), WIN_BLOB)):
            chunk = data[at:at + WIN_BLOB]
            buf = ctypes.create_string_buffer(chunk, len(chunk))
            cred = self.C(Type=1, TargetName=self._target(name, i), CredentialBlobSize=len(chunk),
                          CredentialBlob=ctypes.cast(buf, ctypes.POINTER(ctypes.c_char)), Persist=2,
                          UserName=SERVICE)                                 # 2 = this computer
            if not self.api.CredWriteW(ctypes.byref(cred), 0):
                raise KeychainError(tr('py.keychain', error=ctypes.get_last_error()))

    def delete(self, name):
        i = 0
        while self.api.CredDeleteW(self._target(name, i), 1, 0):
            i += 1


class Memory:
    """for tests"""

    def __init__(self):
        self.items = {}

    def get(self, name):
        return self.items.get(name)

    def put(self, name, value):
        self.items[name] = value

    def delete(self, name):
        self.items.pop(name, None)


_backend = None


def use(backend):
    global _backend
    _backend = backend


def backend():
    global _backend
    if _backend is None:
        if sys.platform == 'darwin':
            _backend = Mac()
        elif sys.platform == 'win32':
            _backend = Windows()
        else:
            raise KeychainError(tr('py.keychain_none'))
    return _backend


def get(name):
    return backend().get(name)


def put(name, value):
    backend().put(name, value)


def delete(name):
    backend().delete(name)
