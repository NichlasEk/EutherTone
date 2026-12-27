"""Optional Firefox integration test. Start server.py first."""
from pathlib import Path
import os
from playwright.sync_api import sync_playwright

with sync_playwright() as pw:
    browser=pw.firefox.launch(executable_path=os.getenv('FIREFOX_BIN'))
    root=Path(__file__).resolve().parents[1]
    for url in ['http://127.0.0.1:5160/',(root/'web/index.html').as_uri()]:
        p=browser.new_page(viewport={'width':320,'height':660})
        p.set_default_timeout(4000)
        calls=[]
        p.on('response',lambda r:calls.append(r.url) if '/switch/' in r.url else None)
        p.goto(url)
        assert p.evaluate('document.documentElement.scrollWidth<=320')
        p.locator('button').nth(1).click()
        for key in '468':
            p.keyboard.press(key)
        p.wait_for_function('document.querySelector("pre").textContent.includes("ANSLUTEN!")')
        assert len(calls)==(4 if url.startswith('http') else 0)
        assert p.locator('.on').count()==9
        p.keyboard.press('0')
        p.wait_for_function('document.querySelectorAll(".on").length<9')
        p.locator('button').last.click()
        p.wait_for_function('document.querySelector("pre").textContent.includes("DRAG 0")')
        assert p.locator('.on').count()==5
        p.locator('button').nth(9).click()
        p.wait_for_function('x!==341')
        print(url,'OK',len(calls),'SID calls')
        p.close()
    browser.close()
