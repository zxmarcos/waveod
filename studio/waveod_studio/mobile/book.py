# Author: Matt Lalumiere
"""The computers a phone app is paired with, one of them in use. The app keeps this as one secret (the Keychain,
the Android Keystore) and asks here what to make of it, so both apps share the rules. A computer is known by the id
it gave when paired."""


def read(stored):
    """the book from what the app had kept: nothing, a book, or the single computer of an older app"""
    if not stored:
        return dict(computers=[], active=None)
    if 'computers' in stored:
        return dict(computers=list(stored['computers']), active=stored.get('active'))
    return dict(computers=[dict(stored)], active=_key(stored))


def _key(computer):
    return computer.get('id') or '%s:%s' % (computer.get('host'), computer.get('port'))


def active(book):
    """the credentials of the computer in use, or None"""
    return next((c for c in book['computers'] if _key(c) == book['active']), None)


def change(stored, op, arg=None):
    """one step: 'add' (the credentials from pairing, which replace that computer's and put it in use), 'use' and
    'forget' (a computer's id), 'port' (of the computer in use) or 'read'. Returns the book to keep, the credentials
    to connect with (None: connect to nothing) and the list the page may see, without any secret"""
    book = read(stored)
    computers = book['computers']
    keys = [_key(c) for c in computers]
    if op == 'add':
        key = _key(arg)
        if key in keys:
            computers[keys.index(key)] = dict(arg)
        else:
            computers.append(dict(arg))
        book['active'] = key
    elif op == 'use':
        if arg not in keys:
            raise ValueError('no such computer')
        book['active'] = arg
    elif op == 'forget':
        book['computers'] = [c for c in computers if _key(c) != arg]
        if book['active'] == arg:
            book['active'] = None
    elif op == 'port':
        current = active(book)
        if current is None or not 0 < int(arg) < 65536:
            raise ValueError('bad port')
        computers[computers.index(current)] = dict(current, port=int(arg))
    elif op != 'read':
        raise ValueError('unknown step')
    shown = [dict(id=_key(c), name=c.get('name', ''), host=c.get('host', ''), port=c.get('port'),
                  active=_key(c) == book['active']) for c in book['computers']]
    return dict(book=book, active=active(book), computers=shown)
