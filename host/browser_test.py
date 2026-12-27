"""Verify playback locally without exporting game media."""
from playwright.sync_api import sync_playwright
import os

with sync_playwright() as pw:
    browser=pw.firefox.launch(executable_path=os.getenv('FIREFOX_BIN'))
    page=browser.new_page(viewport={'width':1366,'height':768})
    page.set_default_timeout(7000)
    errors=[]
    page.on('pageerror',lambda e: errors.append(str(e)))
    page.goto('http://127.0.0.1:5161/')
    page.click('#start')
    page.wait_for_function('frames>25 && audio.state==="running"')
    print(page.evaluate('[frames,peak,audio.state,document.documentElement.scrollHeight]'),flush=True)
    page.keyboard.down('5')
    page.wait_for_function('peak>0.01')
    page.keyboard.up('5')
    page.keyboard.down('4')
    page.wait_for_timeout(300)
    page.keyboard.up('4')
    page.click('#pause')
    page.wait_for_function('paused')
    page.click('#pause')
    page.wait_for_function('!paused')
    assert page.get_by_text('By Apothic TECH and Astra',exact=True).is_visible()
    page.click('#recipe')
    page.wait_for_function('paused && document.querySelector("dialog").open')
    page.click('#closeRecipe')
    page.wait_for_function('!paused')
    page.click('#mute')
    assert page.evaluate('volume.gain.value===0')
    page.click('#mute')
    print(page.evaluate('[frames,peak,audio.currentTime,until,active.size]'),errors,flush=True)
    assert not errors
    page.click('#again')
    page.wait_for_function('frames>5 && frames<20')
    page.set_viewport_size({'width':375,'height':750})
    print('mobile width',page.evaluate('document.documentElement.scrollWidth'))
    browser.close()
