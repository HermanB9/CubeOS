const {chromium}=require('playwright'), fs=require('fs'), assert=require('assert');
fs.mkdirSync('.cache',{recursive:true});
(async()=>{
const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-networking','--disable-component-update','--no-first-run','--disable-sync']});
try{
const page=await browser.newPage({viewport:{width:1230,height:860}}),errors=[];
page.on('pageerror',e=>errors.push(e.message));
let submitted;
await page.route('**/*', route=>{
const url=new URL(route.request().url());
if(url.pathname==='/')return route.fulfill({contentType:'text/html',body:fs.readFileSync('tools/studio.html','utf8')});
if(url.pathname==='/save'||url.pathname==='/cloud'){submitted=route.request().postDataJSON();return route.fulfill({json:{ok:true}})}
return route.fulfill({json:{ips:['192.168.1.2'],ready:true,connected:true,status:'',ip:'192.168.1.2',stats:{cpu:25,mem:50,gpu:96,jg:96,jm:4750,js:8188,jt:72,state:1},config:{source:'local',mode:'off',target:'',gpu:0,pcgpu:0,host:'',user:'',ssh:22,fingerprint:'',game:'',frames:'',keys:Array(9).fill(0),apps:['','','']}}});
});
await page.goto('http://127.0.0.1:49322/');
await page.waitForSelector('#k0',{state:'attached',timeout:3000});
await page.waitForTimeout(400);

await page.screenshot({path:'.cache/studio.png',fullPage:true});
await page.selectOption('#source','ssh');assert(await page.isVisible('#host'));
await page.selectOption('#mode','pid');await page.fill('#target','42');
await page.selectOption('#source','local');await page.click('[data-id=deck]');await page.selectOption('#k0','7');
await page.click('#save');await page.waitForTimeout(100);assert(submitted.keys[0]===7&&submitted.target==='42');
await page.click('[data-id=cloud]')
await page.selectOption('#route','both')
await page.fill('#broker','mqtt.example.test')
await page.fill('#writer','publisher')
await page.fill('#writepass','demo123')
await page.selectOption('#serverCount','3')
await page.click('#readerFields summary')
await page.fill('#reader','read')
await page.fill('#readpass','demo456')
await page.screenshot({path:'.cache/cloud-page.png',fullPage:true})
await page.click('#save')
await page.waitForFunction(()=>document.querySelector('#writepass').value==='')
assert(submitted.pc && submitted.port===8883 && submitted.servers===3 && submitted.reader==='read')
await page.selectOption('#route','server')
await page.click('#save')
await page.waitForTimeout(120)
assert(!submitted.pc&&submitted.servers===3)
await page.setViewportSize({width:390,height:844});
for(let view of ['cloud','device','task','deck','gaming']){
await page.click('[data-id='+view+']');
assert(await page.evaluate(()=>document.body.scrollWidth<=window.innerWidth),view)}
assert.equal(errors.length,0,errors);console.log('PASS browser UI, responsive tabs and settings payload')
 } finally {await browser.close()}
})().catch(e=>{console.error(e.message);process.exitCode=1})
