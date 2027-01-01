"""The API and its reference (api/registry.py, docs/studio_api.md): every operation described, the file current, the
error codes. No pedal. python tests/test_api.py"""
import inspect
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, webapp                                    # noqa: E402
from waveod_studio.api import errors, reference, registry                 # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def main():
    ops = reference.operations()
    listed = [n for subject in registry.SUBJECTS.values() for n in subject]
    check(len(listed) == len(set(listed)), 'no operation listed twice')
    check(not ops - set(listed), 'every operation is in api/registry.py; missing: %s' % sorted(ops - set(listed)))
    check(not set(listed) - ops, 'nothing listed that is gone: %s' % sorted(set(listed) - ops))
    bare = sorted(n for n in ops if not inspect.getdoc(getattr(webapp.Api, n)))
    check(not bare, 'every operation has a docstring; without: %s' % bare)
    silent = sorted(n for s in registry.SUBJECTS.values() for n, (effect, _, _, note) in s.items()
                    if effect == registry.WRITE and not note)
    check(not silent, 'every write says what it replaces: %s' % silent)
    if ops <= set(listed) and not bare:
        with open(reference.DOC, encoding='utf-8') as f:
            have = f.read()
        check(have == reference.render(),
              'docs/studio_api.md is current (else: python -m waveod_studio.api.reference)')
        results = reference._results()
        check(not ops - set(results), 'every operation has a result type in api.ts: %s' % sorted(ops - set(results)))
        gone = sorted(set(results) - ops)
        check(not gone, 'every call the page declares exists: %s' % gone)
        codes = {c for n in ops for c in reference._codes(n)}
        unknown = sorted(c for c in codes if c not in i18n.STRINGS['en'])
        check(codes and not unknown, '%d error codes, all in the catalog; unknown: %s' % (len(codes), unknown))

    check(errors.error_code(RuntimeError(i18n.tr('py.pedal_disconnected'))) == 'py.pedal_disconnected',
          "a message's key is its error code")
    check(errors.error_code(errors.ApiError('py.x', 'a: b')) == 'py.x', 'ApiError carries its own')
    check(errors.error_code(ValueError('plain')) == 'error' and errors.error_code(KeyError()) == 'error',
          "without one: 'error'")
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
