import { expect, test } from '@playwright/test';

test('all seven sections navigate and stay in simulation mode', async ({ page }) => {
  await page.goto('/');
  for (const section of [
    'Home',
    'Play',
    'Personality',
    'Voice',
    'Studio',
    'Diagnostics',
    'Settings',
  ]) {
    await page.getByRole('button', { name: section, exact: true }).click();
    await expect(page.getByRole('heading', { level: 1 })).toBeVisible();
    await expect(page.getByText('SIMULACIÓN', { exact: false }).first()).toBeVisible();
  }
  await expect(page.getByText('El hardware no está conectado')).toBeVisible();
});

test('STOP clears simulated arming and reports the stop', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await page.getByRole('switch', { name: 'Cambiar armado simulado' }).click();
  await page.getByRole('button', { name: 'STOP' }).click();
  await expect(page.getByRole('status')).toContainText('Parada simulada · desarmado');
  await expect(page.getByRole('switch', { name: 'Cambiar armado simulado' })).toHaveAttribute(
    'aria-checked',
    'false',
  );
});

test('simulated motion requires ARM, while STOP remains available', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await page.getByRole('button', { name: 'Avanzar' }).click();
  await expect(page.getByRole('status')).toContainText('Arma EWOK en Play');
  await page.getByRole('switch', { name: 'Cambiar armado simulado' }).click();
  await page.getByRole('button', { name: 'Avanzar' }).click();
  await expect(page.getByRole('status')).toContainText('Caminar · solo simulación');
  await page.getByRole('button', { name: 'STOP' }).click();
  await expect(page.getByRole('switch', { name: 'Cambiar armado simulado' })).toHaveAttribute(
    'aria-checked',
    'false',
  );
});

test('voice gaze commands move the simulated head and require arming', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Voice', exact: true }).click();
  await page.getByRole('button', { name: '“EWOK, mira a la izquierda”' }).click();
  await expect(page.getByRole('status')).toContainText('Arma EWOK en Play');
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await page.getByRole('switch', { name: 'Cambiar armado simulado' }).click();
  await page.getByRole('button', { name: 'Voice', exact: true }).click();
  await page.getByRole('button', { name: '“EWOK, mira a la izquierda”' }).click();
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await expect(page.getByRole('slider', { name: 'Giro de cabeza' })).toHaveValue('-15');
});

test('personality controls update OLED preview expressions', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Personality', exact: true }).click();
  for (const expression of [
    'Normal',
    'Feliz',
    'Triste',
    'Enojado',
    'Curioso',
    'Sorprendido',
    'Dormido',
    'Parpadeo',
    'Mirada izquierda',
    'Mirada derecha',
  ]) {
    await page.getByRole('button', { name: expression, exact: true }).click();
    await expect(page.locator('.oled-face')).toHaveAttribute('data-expression', expression);
  }
});

test('Studio controls update ordered joint references and the filter plot', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await page.getByRole('slider', { name: 'Pata delantera izquierda' }).fill('12');
  await expect(page.getByText('12°', { exact: true })).toBeVisible();
  await page.getByRole('slider', { name: 'Frecuencia de corte del filtro EMA' }).fill('6');
  await expect(page.getByText('Frecuencia de corte · 6.0 Hz')).toBeVisible();
  await expect(page.getByText('No conectada al firmware.')).toBeVisible();
});

test('automatic theme follows system preference and saves the selection', async ({ page }) => {
  await page.emulateMedia({ colorScheme: 'dark' });
  await page.goto('/');
  await page.getByRole('button', { name: 'Settings', exact: true }).click();
  await page.getByRole('button', { name: 'Auto', exact: true }).click();
  await expect(page.locator('html')).toHaveAttribute('data-theme', 'dark');
  await expect.poll(() => page.evaluate(() => localStorage.getItem('ewok-theme'))).toBe('auto');
});

test('diagnostics can inject simulated link loss and CRC errors', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Diagnostics', exact: true }).click();
  await page.getByRole('button', { name: 'Simular pérdida de conexión' }).click();
  await expect(page.getByText('Pérdida simulada', { exact: true })).toBeVisible();
  await page.getByRole('button', { name: 'Inyectar error CRC' }).click();
  await expect(page.getByText('Error CRC simulado', { exact: false }).first()).toBeVisible();
  await page.getByRole('button', { name: 'Restablecer enlace simulado' }).click();
  await expect(page.getByText('Reconexión simulada', { exact: false }).first()).toBeVisible();
});

test('mobile layout has no horizontal overflow', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  const widths = await page.evaluate(() => ({
    viewport: innerWidth,
    document: document.documentElement.scrollWidth,
  }));
  expect(widths.document).toBeLessThanOrEqual(widths.viewport);
});
