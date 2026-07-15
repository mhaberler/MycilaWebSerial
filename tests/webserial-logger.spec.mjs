import { test, expect } from '@playwright/test';

const URL = process.env.WEBSERIAL_URL ?? 'http://10.100.100.74/webserial';

test('WebSerial logger toggle via browser', async ({ page }) => {
  await page.goto(URL, { waitUntil: 'domcontentloaded', timeout: 15000 });

  const record = page.locator('#record');
  const input = page.locator('#command-text');
  const button = page.locator('#command-button');

  await expect(record).toContainText('[WebSerial] Connected successfully.', { timeout: 15000 });
  await expect(input).toBeEnabled();

  async function send(cmd) {
    await input.fill(cmd);
    await button.click();
    await page.waitForTimeout(1500);
  }

  const before = await record.inputValue();

  await send('log webserial');
  await expect(record).toContainText('[LOGGER] webserial received:', { timeout: 5000 });
  await expect(record).toContainText('[LOGGER] Log output set to webserial');

  await send('log both');
  await expect(record).toContainText('[LOGGER] Log output set to both');

  const after = await record.inputValue();
  expect(after.length).toBeGreaterThan(before.length);
});
