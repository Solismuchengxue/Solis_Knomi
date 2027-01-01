// Run against the single-file production bundle. Every HTTP and WS route is local.
const { chromium } = require(process.argv[2] || 'playwright');
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const fixture = name => fs.readFileSync(path.resolve(__dirname, name));
async function run(browser) {
    const page = await browser.newPage({locale:'zh-CN', viewport:{width:390,height:720}});
    page.setDefaultTimeout(3000);
    const errors = [], logs = [], writes = [];
    page.on('pageerror', e => errors.push(e.message));
    page.on('console', e => logs.push(e.text()));
    await page.routeWebSocket('**/ws', () => {});
    const gif = fixture('../../data/Standby.gif');
    const files = new Map([['Home.gif', gif.length], ['config.json', 50]]);
    let configured = true, otaStatus = 500;
    await page.route('**/*', async route => {
        const req = route.request(), url = new URL(req.url()), p = url.pathname;
        if (url.hostname !== 'knomi.test') return route.abort();
        if (p === '/') return route.fulfill({contentType:'text/html', body:fixture('../dist/index.html')});
        if (p === '/api/status') return route.fulfill({json:{ssid:'Lab',pass:'demo-test-only',ip:'192.0.2.15',
            hostname:'knomi',appOnly:true,firmwareVersion:'1.2.0',printProgressMethod:'slicer',
            skipStandbyAlternation:false, accentColor:'#ff0000',backgroundColor:'#0'}});
        if (p === '/api/auth/status') return route.fulfill({json:{configured}});
        if (p === '/api/scanWifi') return route.fulfill({json:[{name:'Studio',signal:-55}]});
        if (p === '/api/listFiles') return route.fulfill({json:{total:1048576,used:672000,
            files:Array.from(files,([name,size])=>({name,size}))}});
        if (p.startsWith('/fs/') && files.has(p.slice(4))) return route.fulfill({body:gif,contentType:'image/gif'});
        if(req.method()==='GET') { errors.push(p); return route.abort(); }
        const body = req.postDataBuffer()?.toString('latin1') || '';
        writes.push([p,req.method(),body]);
        if (p === '/api/uploadFile') {
            const name = /name="filename"\r\n\r\n(\w+\.gif)\r\n/.exec(body)?.[1];
            if (req.method() === 'DELETE') files.delete(name);
            else if (body.includes('filename="'+name+'"\r\nContent-Type: image/gif\r\n\r\nGIF')) files.set(name,gif.length);
        }
        return route.fulfill({status:p==='/update'?otaStatus:200,body:'OK'});
    });
    const el = s => page.locator(s);
    const click = s => el(s).click();
    const nav = key => click('[data-page='+key+']');
    await page.goto('http://knomi.test/#/setup');
    await el('#kwifi').waitFor();
    assert.deepEqual(await el('nav [data-page]').allTextContents(), ['设置','维护','主题','宏示例']);
    assert.equal(await el('#kwifi').getAttribute('type'),'password');
    assert.equal(await el('#kpass').count(),0);
    await click('#keye');
    assert.equal(await el('#kwifi').getAttribute('type'),'text');
    await nav('update');
    await page.getByText('修改管理员密码').waitFor();
    await nav('setup');
    assert.equal(await el('#kwifi').getAttribute('type'),'password');
    await click('#kssid');
    await click('.knet button');
    await click('#ksave');
    await page.waitForFunction(()=>!document.querySelector('#ksave:disabled'));
    assert.equal(writes[0][0],'/api/configwifi');
    for(const item of ['Studio','demo-test-only','slicer','192.0.2.15','knomi','false']) assert(writes[0][2].includes('\r\n\r\n'+item+'\r\n'));
    assert(!logs.join('').includes('demo-test-only'));
    assert(!(await el('body').textContent()).includes('您可爱的'));
    await nav('theme');
    for (const [i,tab] of ['打印状态','设备动作','系统状态'].entries()) {
        await page.getByText(tab,{exact:true}).click();
        assert.equal(await el('.krow').count(),[8,8,7][i]);
        assert.equal(await el('.kdefault').count(),[4,3,1][i]);
        assert(!(await el('#klist').innerText()).includes('config.json'));
    }
    await el('.ktabs button').nth(1).click();
    await el('.krow').filter({hasText:'Home.gif'}).locator('.kthumb').click();
    assert.equal(await el('dialog[open] a').getAttribute('href'),
        'https://github.com/Solismuchengxue/Solis_Knomi/blob/main/data/Home.gif');
    await click('dialog[open] .kclose');
    await el('.ktabs button').first().click();
    const row = el('.krow').filter({hasText:'Paused.gif'});
    await row.locator('.kthumb').click();
    await click('dialog[open] .kclose');
    await row.locator('input').setInputFiles({name:'demo.gif', mimeType:'image/gif', buffer:gif});
    await row.getByText('替换').waitFor();
    await row.locator('.kthumb').click();
    await click('dialog[open] .krestore');
    await row.getByText('上传 GIF').waitFor();
    assert.deepEqual(writes.slice(1).map(w=>w[1]),['POST','DELETE']);
    await nav('macro');
    const cfg = fixture('../src/knomi.cfg').toString().replaceAll('\r\n','\n');
    assert.equal((await el('#kcfg').textContent()).trim(),cfg.trim());
    await page.evaluate(()=>document.addEventListener('copy',()=>{ window.copied = getSelection().toString(); }));
    await click('#kcopy');
    assert.equal((await page.evaluate(()=>window.copied)).trim(),cfg.trim());
    for (const lang of ['zh','en']) {
        if(lang==='en') await click('#klang');
        for (const [width,height] of [[320,568],[360,640],[390,720],[430,850]]) {
            await page.setViewportSize({width,height});
            for (const key of ['macro','theme','setup','update']) {
                await nav(key);
                await el('[data-panel='+key+']').waitFor();
                const dims = await page.evaluate(() => {
                    const body = document.querySelector('.kbody'), code=document.querySelector('#kcfg');
                    return [document.documentElement.scrollHeight-innerHeight,document.querySelector('nav').scrollWidth-document.querySelector('nav').clientWidth,
                        body.scrollHeight-body.clientHeight, code && code.scrollHeight-code.clientHeight];
                });
                assert(dims[0]<=1 && dims[1]<=1 && (height<640 || dims[2]<=1) && (key!=='macro'||dims[3]>0),
                    JSON.stringify({lang,key,width,height,dims}));
            }
        }
    }
    configured=false;
    await page.reload();
    await page.getByText('Set administrator password').waitFor();
    await el('#kfile').setInputFiles({name:'firmware.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(1024)});
    await click('#kupload');
    await page.getByText(/outcome unknown/).waitFor();
    assert.equal(writes.filter(w=>w[0]==='/update').length,1);
    assert(writes.at(-1)[2].includes('name="firmware"; filename="firmware"'));
    assert(await el('#kupload').isDisabled());
    assert.deepEqual(errors,[]);
    console.log('PASS production UI: settings, 23 states, preview/replace/restore, copy, 32 layouts, auth and OTA guard');
}
(async()=>{
    const browser = await chromium.launch({headless:true,executablePath:process.argv[3]});
    try { await run(browser); } finally { await browser.close(); }
})().catch(e=>{console.error(e);process.exitCode=1;});
