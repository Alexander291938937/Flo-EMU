import {chromium} from 'playwright';
import assert from 'node:assert/strict';
const browser=await chromium.launch({executablePath:process.env.CHROME_PATH||undefined,args:['--mute-audio','--no-sandbox','--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader']});
try {
 for(const [width,height] of [[360,800],[768,1024],[1440,1000]]){
  const page=await browser.newPage({viewport:{width,height},deviceScaleFactor:1});
  const errors=[];page.on('pageerror',e=>errors.push(String(e)));
  await page.goto(new URL('../index.html',import.meta.url).href);
  await page.waitForTimeout(1400);
  assert.match(await page.locator('#modelName').textContent(),/PC128 Olivetti Prodest \(FLO-EMU Edition\)/i);
  assert.match(await page.title(),/0\.4\.5/);
  const checkWidth=async()=>assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1),'Page horizontal overflow');
  await checkWidth();
  for(const tab of ['chips','media','states','preferences']){
   await page.locator('[data-tab="'+tab+'"]').click();
   await checkWidth();
  }
  await page.locator('[data-option="sound"]').click();
  assert.equal(await page.locator('#psgAddress').inputValue(),'0');
  await page.locator('#psgAddress').selectOption('255');
  assert.equal(await page.locator('#psgAddress').inputValue(),'255');
  await page.locator('#psgAddress').selectOption('0');
  await page.locator('#recentTab').click();
  await page.locator('#recentFirmware').click();await checkWidth();
  await page.locator('#recentTapes').click();await checkWidth();
  await page.locator('[data-tab="chips"]').click();
  await page.locator('#basic128').click();await page.waitForTimeout(1200);
  await page.getByRole('button',{name:'Piatto',exact:true}).click();await checkWidth();
  const keyboard=page.locator('button[data-input="keys"]');await keyboard.click();await checkWidth();await keyboard.click();
  const joy=page.locator('button[data-input="joy"]');if(await joy.count()){await joy.click();await checkWidth();await joy.click()}
  assert.deepEqual(errors,[]);
  console.log('PASS',width+'×'+height,'boot, layout, navigation, BASIC, PSG, Recenti, keyboard');
  await page.close();
 }
} finally {await browser.close()}
