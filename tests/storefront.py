"""Run with Python 3 and Playwright after npm run build. No external traffic needed."""
from pathlib import Path
from functools import partial
from http.server import ThreadingHTTPServer, SimpleHTTPRequestHandler
from threading import Thread
from os import environ
from playwright.sync_api import sync_playwright
import json

root = Path(__file__).resolve().parents[1] / 'out'
class Quiet(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

def check(p, url, width):
    p.set_viewport_size({'width':width,'height':900})
    p.goto(url, wait_until='networkidle')
    p.set_default_timeout(3800)
    loc = p.locator
    def fits():
        assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"), width
    fits()
    assert loc('.card').count()==8
    assert loc('.trio b').inner_text()=='$119'
    assert loc('.trio').get_attribute("href")=="#bundle"
    schema = json.loads(loc('script[type="application/ld+json"]').text_content())
    assert len(schema['@graph'])==8 and all('offers' not in x for x in schema['@graph'])
    assert loc('[href*="stripe.com"]').count()==0
    for name in ['HADES','MORPHEUS','KEEL 808','HADES SEQ']:
        assert loc('h1').inner_text()==name
        fits()
        loc('.hardware img').evaluate('x=>x.decode()')
        for box in ['h1','.intro','.stage .actions']:
            rect=loc(box).bounding_box()
            assert rect['x'] >= 0 and rect['x']+rect['width']<=width+1,(width,box,rect)
        loc('[aria-label="Next instrument"]').click()
    assert loc('h1').inner_text()=='HADES'
    for label,n in [('Instruments',5),('Effects',1),('Tools',2),('All plugins',8)]:
        p.get_by_role('button',name=label,exact=True).click()
        assert loc('.card').count()==n
        assert loc('.trio').count()==int(n==8)
    for card in loc('.product').all():
        name=card.locator('h3').inner_text().strip()
        card.locator('img').evaluate('x=>{x.loading="eager";return x.decode()}')
        card.focus()
        p.keyboard.press("Enter")
        loc('dialog[open]').wait_for()
        assert loc('#product-name').inner_text()==name
        assert loc('dialog').evaluate('d=>d.scrollWidth<=d.clientWidth+1'), name
        assert loc('.views button').count()=={'ZEUS':5,'KEEL 808':2}.get(name,0)
        loc('.gallery img').evaluate("x=>x.decode()")
        for button in loc('.views button').all():
            button.click()
            loc('.gallery img').evaluate("x=>x.decode()")
            assert button.get_attribute('aria-pressed')=='true'
        p.keyboard.press('Escape')
        loc('dialog').wait_for(state='hidden')
        assert card.evaluate('el=>el===document.activeElement'),('focus',name)
    print('PASS',width,'catalog, slides, filters, artwork, full galleries, keyboard and focus',flush=True)
    for i,total in enumerate([0,49,99,119,29,78,119,119]):
        p.get_by_text('Clear selection',exact=True).click()
        for j in range(3):
            if i&(1<<j):
                loc('.order-item').nth(j).press("Space")
        assert loc('.order-total span').inner_text()=='$'+str(total)
        assert loc('.order-item[aria-pressed=true]').count()==i.bit_count()
        assert not loc('[href*="stripe.com"]').count()
    for item in loc('summary').all():
        item.click()
        assert item.locator('..').get_attribute('open') is not None
        item.click()
    print('PASS',width,'8 pricing combinations, no checkout, FAQ',flush=True)
    for i,slug in enumerate(['morpheus','hades-seq','hades','hades-seq']):
        loc('.card .play').nth(i).click()
        p.wait_for_function('s=>{let a=document.querySelector("audio");return a.src.endsWith(s+".mp3") && !a.paused && a.currentTime>0.08}',arg=slug)
        assert loc('audio').count()==1
        fits()
    loc('aside .play').click()
    assert loc('audio').evaluate("x=>x.paused")
    loc('.scrub input').press('End')
    loc('.scrub input').press('Home')
    loc('.scrub input').press('ArrowRight')
    assert loc('audio').evaluate("x=>x.currentTime < 1")
    loc('aside .play').click()
    p.wait_for_function('!document.querySelector("audio").paused')
    loc('.hardware').click()
    loc('dialog .player').wait_for()
    loc('.info .play').click()
    p.wait_for_function('document.querySelector("audio").src.endsWith("hades.mp3")')
    loc('dialog .player .close').click()
    assert loc('audio').evaluate("x=>x.paused")
    loc('.exit').click()
    print('PASS',width,'4 demo buttons, playback, seek, switch, pause, resume, dialog and stop',flush=True)
    p.goto(url+'#zeus')
    loc('dialog[open]').wait_for()
    loc('.info .btn').click()
    loc('dialog').wait_for(state='hidden')
    assert p.url.endswith('#bundle'),p.url
    assert loc('#bundle').evaluate('el=>Math.abs(el.getBoundingClientRect().top)<100')
    fits()
    if environ.get('AXE_JS'):
        p.add_script_tag(path=environ['AXE_JS'])
        failures = p.evaluate('''async()=> (await axe.run()).violations.map(x=>[x.id,x.nodes.slice(0,3).map(n=>n.target)])''')
        print('Accessibility',width,failures,flush=True)
        assert not failures
    print('PASS',width,'deep link and bundle jump',flush=True)

def main():
    assert (root/'index.html').exists()
    for f in root.rglob('*'):
        if f.is_file() and f.suffix in ('.js','.txt','.html','.json'):
            assert b'buy.stripe.com/test' not in f.read_bytes(), f
    server=ThreadingHTTPServer(('127.0.0.1',0),partial(Quiet,directory=str(root)))
    Thread(target=server.serve_forever, daemon=True).start()
    url=f'http://127.0.0.1:{server.server_port}/'
    with sync_playwright() as pw:
        b=pw.chromium.launch(executable_path=environ.get('CHROMIUM_PATH'))
        print('Chromium',b.version)
        p=b.new_page(reduced_motion='reduce')
        errors=[]
        p.on('pageerror',lambda e:errors.append(str(e)))
        p.on('response',lambda r:errors.append((r.url,r.status)) if r.status>=400 else None)
        p.on('request',lambda r:errors.append(r.url) if not r.url.startswith(url) else None)
        for width in [1440,390,320,805]:
            check(p,url,width)
        p.goto(url+'thank-you/',wait_until='networkidle')
        assert 'does not verify payment' in p.locator('main').inner_text()
        p.goto(url+'404.html',wait_until='networkidle')
        assert 'Page not found' in p.locator('h1').inner_text()
        assert not errors,errors
        print('PASS local resources, no runtime errors, 404 and checkout return')
        b.close()
    server.shutdown()
if __name__ == '__main__':
    main()
