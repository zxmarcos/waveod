"""The computers a phone app is paired with (mobile/book.py), and the host's `book` message.
    python tests/test_mobile_book.py
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio.mobile import book, host  # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def computer(n, **more):
    return dict(dict(id='c%d' % n, name='Mac %d' % n, host='10.0.0.%d' % n, port=47815, secure=True,
                     token='secret%d' % n, fingerprint='ab', device_id='d%d' % n), **more)


def names(result):
    return [(c['id'], c['active']) for c in result['computers']]


def raises(*args):
    try:
        book.change(*args)
    except ValueError:
        return True
    return False


def main():
    empty = book.change(None, 'read')
    check(empty['active'] is None and empty['computers'] == [], 'nothing kept: no computer')
    old = book.change(computer(1), 'read')
    check(old['active'] == computer(1) and names(old) == [('c1', True)], 'the one computer of an older app is kept')

    two = book.change(computer(1), 'add', computer(2))
    check(names(two) == [('c1', False), ('c2', True)], 'pairing another adds it and puts it in use')
    check('secret' not in repr(two['computers']) and 'token' not in repr(two['computers']), 'the list has no secret')
    again = book.change(two['book'], 'add', computer(1, token='new'))
    check(names(again) == [('c1', True), ('c2', False)] and again['active']['token'] == 'new',
          'pairing the same computer again replaces it')

    used = book.change(two['book'], 'use', 'c1')
    check(used['active']['id'] == 'c1' and sum(c['active'] for c in used['computers']) == 1, 'one in use at a time')
    moved = book.change(used['book'], 'port', 5000)
    check(moved['active']['port'] == 5000 and moved['book']['computers'][1]['port'] == 47815,
          'the port changes for the one in use only')
    check(two['book']['computers'][0]['port'] == 47815, 'the book given is not changed in place')

    other = book.change(used['book'], 'forget', 'c2')
    check(other['active']['id'] == 'c1' and names(other) == [('c1', True)], 'forgetting another keeps the one in use')
    gone = book.change(used['book'], 'forget', 'c1')
    check(gone['active'] is None and names(gone) == [('c2', False)],
          'forgetting the one in use connects to nothing, and keeps the others')
    check(raises(used['book'], 'use', 'c9'), 'an unknown computer is refused')
    check(raises(gone['book'], 'port', 5000) and raises(used['book'], 'port', 70000), 'a bad port is refused')

    h = host.Host(lambda obj: None)
    reply = h.handle(dict(id=1, name='book', args=[computer(1), 'add', computer(2)]))
    check(reply['ok'] and reply['result']['active']['id'] == 'c2', 'the app asks through the host')
    check(h.handle(dict(id=2, name='book', args=[None, 'use', 'c1']))['ok'] is False, 'a refusal is told to the app')
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
