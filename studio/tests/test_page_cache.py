"""The window never shows an older build's page (webapp.fresh_page): the HTTP cache is emptied, cookies are kept.
No window, and no real WebKit: stand-ins take its place.
    python tests/test_page_cache.py
"""
import os
import sys
import tempfile
import types

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import webapp  # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def put(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w') as f:
        f.write(text)


def fake_webkit(answers):
    """stand-ins for pyobjc's Foundation and WebKit: the removal ends on the run loop's second turn, as WebKit's
    does only while the loop runs. Returns what was asked and done."""
    log = dict(removed=[], turns=0, ended=False)
    pending = []

    def remove(types_, since, handler):
        log['removed'].append((set(types_), since))
        pending.append(handler)

    def run_until(date):
        log['turns'] += 1
        if answers and log['turns'] == 2:
            log['ended'] = True
            pending.pop()()

    store = types.SimpleNamespace(removeDataOfTypes_modifiedSince_completionHandler_=remove)
    loop = types.SimpleNamespace(runUntilDate_=run_until)
    sys.modules['WebKit'] = types.SimpleNamespace(
        WKWebsiteDataStore=types.SimpleNamespace(defaultDataStore=lambda: store),
        WKWebsiteDataTypeDiskCache='disk', WKWebsiteDataTypeMemoryCache='memory',
        WKWebsiteDataTypeCookies='cookies')
    sys.modules['Foundation'] = types.SimpleNamespace(
        NSDate=types.SimpleNamespace(distantPast=lambda: 'past', dateWithTimeIntervalSinceNow_=lambda s: s),
        NSRunLoop=types.SimpleNamespace(currentRunLoop=lambda: loop))
    return log


def main():
    real = sys.platform
    with tempfile.TemporaryDirectory() as tmp:
        index = os.path.join(tmp, 'web', 'index.html')
        storage = os.path.join(tmp, 'webview')
        put(index, 'build 1')

        sys.platform = 'darwin'
        log = fake_webkit(answers=True)
        webapp.fresh_page(index, storage)
        check(log['removed'] == [({'disk', 'memory'}, 'past')], 'macOS: the whole HTTP cache, and nothing else')
        check(log['ended'], 'macOS: waited until the cache was emptied')
        webapp.fresh_page(index, storage)
        check(len(log['removed']) == 2, 'macOS: emptied again with the same page (another app\'s cache may be older)')

        fake_webkit(answers=False)
        check(webapp.clear_webkit_cache(timeout=0.05) is False, 'macOS: no answer from WebKit, the Studio still starts')
        sys.modules['WebKit'] = None                # makes `import WebKit` fail
        check(webapp.clear_webkit_cache() is False, 'macOS: without WebKit, the Studio still starts')

        sys.platform = 'win32'
        log = fake_webkit(answers=True)
        profile = os.path.join(storage, 'EBWebView', 'Default')
        cached = os.path.join(profile, 'Cache', 'data')
        cookies = os.path.join(profile, 'Network', 'Cookies')
        put(cached, 'page')
        put(cookies, 'sign-in')
        webapp.fresh_page(index, storage)
        check(not os.path.exists(cached) and os.path.exists(cookies), 'Windows: the cache emptied, cookies kept')
        put(cached, 'page')
        webapp.fresh_page(index, storage)
        check(os.path.exists(cached), 'Windows: the same page, the cache kept')
        put(index, 'build 2')
        webapp.fresh_page(index, storage)
        check(not os.path.exists(cached), 'Windows: a new page, the cache emptied')
        check(not log['removed'], 'Windows: WebKit not touched')
    sys.platform = real
    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
