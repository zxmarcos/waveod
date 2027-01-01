# Author: Matt Lalumiere
"""Announces the service as _waveod._tcp with the system's own DNS-SD responder, through ctypes: Bonjour
(libSystem) on macOS, dnsapi on Windows 10 and later. Without it the phone is given the address by hand, so a
failure here is never an error."""
import ctypes
import logging
import socket
import sys

from waveod_studio.remote import wire

log = logging.getLogger('waveod.service')


def txt_record(txt):
    """the wire form of a TXT record"""
    out = bytearray()
    for k, v in txt.items():
        item = ('%s=%s' % (k, v)).encode('utf-8')[:255]
        out += bytes([len(item)]) + item
    return bytes(out)


class _Mac:
    def __init__(self, name, port, txt):
        lib = ctypes.CDLL('/usr/lib/libSystem.B.dylib')
        register = lib.DNSServiceRegister
        register.restype = ctypes.c_int32
        register.argtypes = [ctypes.POINTER(ctypes.c_void_p), ctypes.c_uint32, ctypes.c_uint32, ctypes.c_char_p,
                             ctypes.c_char_p, ctypes.c_char_p, ctypes.c_char_p, ctypes.c_uint16, ctypes.c_uint16,
                             ctypes.c_char_p, ctypes.c_void_p, ctypes.c_void_p]
        lib.DNSServiceRefDeallocate.argtypes = [ctypes.c_void_p]
        self._lib, self._ref = lib, ctypes.c_void_p()
        record = txt_record(txt)
        # with no callback the daemon registers and renames on a clash by itself; the port is in network order
        err = register(ctypes.byref(self._ref), 0, 0, name.encode('utf-8')[:63], wire.SERVICE_TYPE.encode(), None,
                       None, socket.htons(port), len(record), record, None, None)
        if err:
            raise OSError('DNSServiceRegister %d' % err)

    def close(self):
        ref, self._ref = self._ref, ctypes.c_void_p()
        if ref:
            self._lib.DNSServiceRefDeallocate(ref)


class _Windows:
    """DnsServiceRegister (windns.h). Not yet tried on Windows."""

    def __init__(self, name, port, txt):
        from ctypes import wintypes as w

        class INSTANCE(ctypes.Structure):
            _fields_ = [('pszInstanceName', w.LPWSTR), ('pszHostName', w.LPWSTR), ('ip4Address', ctypes.c_void_p),
                        ('ip6Address', ctypes.c_void_p), ('wPort', w.WORD), ('wPriority', w.WORD),
                        ('wWeight', w.WORD), ('dwPropertyCount', w.DWORD), ('keys', ctypes.POINTER(w.LPWSTR)),
                        ('values', ctypes.POINTER(w.LPWSTR)), ('dwInterfaceIndex', w.DWORD)]

        COMPLETE = ctypes.WINFUNCTYPE(None, w.DWORD, ctypes.c_void_p, ctypes.POINTER(INSTANCE))

        class REQUEST(ctypes.Structure):
            _fields_ = [('Version', w.ULONG), ('InterfaceIndex', w.ULONG),
                        ('pServiceInstance', ctypes.POINTER(INSTANCE)), ('pRegisterCompletionCallback', COMPLETE),
                        ('pQueryContext', ctypes.c_void_p), ('hCredentials', w.HANDLE),
                        ('unicastEnabled', w.BOOL)]

        api = ctypes.WinDLL('dnsapi')
        api.DnsServiceConstructInstance.restype = ctypes.POINTER(INSTANCE)
        api.DnsServiceConstructInstance.argtypes = [w.LPCWSTR, w.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, w.WORD,
                                                    w.WORD, w.WORD, w.DWORD, ctypes.POINTER(w.LPCWSTR),
                                                    ctypes.POINTER(w.LPCWSTR)]
        keys = (w.LPCWSTR * len(txt))(*txt)
        values = (w.LPCWSTR * len(txt))(*[str(v) for v in txt.values()])
        label = name.replace('.', ' ')
        instance = api.DnsServiceConstructInstance('%s.%s.local' % (label, wire.SERVICE_TYPE),
                                                   '%s.local' % socket.gethostname().split('.')[0], None, None,
                                                   port, 0, 0, len(txt), keys, values)
        if not instance:
            raise OSError('DnsServiceConstructInstance')
        self._api, self._instance = api, instance
        self._callback = COMPLETE(lambda status, context, result: None)
        self._request = REQUEST(1, 0, instance, self._callback, None, None, False)
        status = api.DnsServiceRegister(ctypes.byref(self._request), None)
        if status != 9506:                                  # DNS_REQUEST_PENDING
            api.DnsServiceFreeInstance(instance)
            raise OSError('DnsServiceRegister %d' % status)

    def close(self):
        if self._instance is not None:
            self._api.DnsServiceDeRegister(ctypes.byref(self._request), None)
            self._instance = None                           # freed with the process: the callback may still use it


def advertise(name, port, txt):
    """an object with close(), or None when this system could not announce"""
    try:
        if sys.platform == 'darwin':
            return _Mac(name, port, txt)
        if sys.platform == 'win32':
            return _Windows(name, port, txt)
    except (OSError, AttributeError, ValueError) as e:
        log.warning('not announced on the network: %s', e)
    return None
