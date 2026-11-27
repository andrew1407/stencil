// What a peer is told this browser is called: the browser and the system from the agent, never the
// open image's name, which only this browser's own tabs see in the tab relay.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { deviceName } from '../../../js/net/pair/deviceName.js';
import { PairController } from '../../../js/net/pair/controller.js';

const UA = {
  firefoxLinux: 'Mozilla/5.0 (X11; Linux x86_64; rv:130.0) Gecko/20100101 Firefox/130.0',
  safariMac: 'Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Safari/605.1.15',
  chromeAndroid: 'Mozilla/5.0 (Linux; Android 14) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0 Mobile Safari/537.36',
  safariIphone: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1',
  edgeWindows: 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0 Safari/537.36 Edg/130.0',
};
const hints = (brands, platform) => ({ userAgentData: { brands: brands.map((brand) => ({ brand })), platform } });

test('the device name is the browser on the system, from client hints or the agent', () => {
  assert.equal(deviceName(hints(['Not=A?Brand', 'Google Chrome', 'Chromium'], 'macOS')), 'Chrome on macOS');
  assert.equal(deviceName(hints(['Microsoft Edge', 'Chromium'], 'Windows')), 'Edge on Windows');
  assert.equal(deviceName({ userAgent: UA.firefoxLinux }), 'Firefox on Linux');
  assert.equal(deviceName({ userAgent: UA.safariMac }), 'Safari on macOS');
  assert.equal(deviceName({ userAgent: UA.chromeAndroid }), 'Chrome on Android');
  assert.equal(deviceName({ userAgent: UA.safariIphone }), 'Safari on iOS');
  assert.equal(deviceName({ userAgent: UA.edgeWindows }), 'Edge on Windows');
  assert.equal(deviceName({}), 'Stencil');
});

test('a peer never hears the open image\'s name; this browser\'s other tabs do', (t) => {
  const pairing = new PairController({ imageBaseName: 'secret-plan' });
  t.after(() => pairing.dispose());
  assert.notEqual(pairing.displayName(), 'secret-plan');
  assert.equal(pairing.displayName(), deviceName());
  assert.equal(pairing.relay.name(), 'secret-plan');
});
