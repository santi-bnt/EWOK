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

test('Home avatar is a provisional four-legged V2 illustration with expressive OLED and USB-C tail', async ({
  page,
}) => {
  await page.goto('/');
  const avatar = page.getByTestId('ewok-v2-avatar').first();
  await expect(avatar).toHaveAttribute('aria-label', /EWOK cuadrúpedo V2, ilustración provisional/);
  await expect(avatar.locator('.leg')).toHaveCount(4);
  await expect(avatar.locator('.upper-segment')).toHaveCount(4);
  await expect(avatar.locator('.passive-knee')).toHaveCount(4);
  await expect(avatar.locator('.lower-segment')).toHaveCount(4);
  await expect(avatar.locator('.flat-foot')).toHaveCount(4);
  await expect(avatar.locator('.oled-screen')).toHaveAttribute('data-expression', 'Feliz');
  await expect(avatar.locator('.usb-c-port')).toBeVisible();
  await expect(page.getByText('Ilustración V2 provisional · simulación')).toBeVisible();

  await page.getByRole('button', { name: 'Personality', exact: true }).click();
  await page.getByRole('button', { name: 'Triste', exact: true }).click();
  await page.getByRole('button', { name: 'Home', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-avatar').first().locator('.oled-screen')).toHaveAttribute(
    'data-expression',
    'Triste',
  );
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
  await expect(page.getByTestId('ewok-v2-avatar').first()).toHaveClass(/walking/);
  await page.getByRole('button', { name: 'STOP' }).click();
  await expect(page.getByTestId('ewok-v2-avatar').first()).not.toHaveClass(/walking/);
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

test('Studio control inputs update all analytical charts and model contract', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await page.getByRole('slider', { name: 'Pata delantera izquierda' }).fill('12');
  await expect(page.getByText('12°', { exact: true })).toBeVisible();
  for (const graph of [
    'time-response',
    'frequency-response',
    'angular-references',
    'joint-velocity',
    'joint-acceleration',
  ]) {
    await expect(page.getByTestId(`chart-${graph}`).getByRole('img')).toBeVisible();
  }
  await expect(page.getByRole('heading', { name: 'Contrato de articulaciones' })).toBeVisible();
  await expect(
    page.getByText('5 activas · 4 pasivas estimadas · 9 nodos declarados'),
  ).toBeVisible();
  await expect(page.getByText('GLB pendiente')).toBeVisible();

  const references = page
    .getByTestId('chart-angular-references')
    .locator('path[data-series="Pata delantera izquierda"]');
  const beforeAmplitude = await references.getAttribute('d');
  await page.getByRole('slider', { name: 'Amplitud de marcha' }).fill('24');
  await expect(references).not.toHaveAttribute('d', beforeAmplitude ?? '');

  const beforeFrequency = await references.getAttribute('d');
  await page.getByRole('slider', { name: 'Frecuencia de marcha' }).fill('1.2');
  await expect(references).not.toHaveAttribute('d', beforeFrequency ?? '');

  const velocity = page
    .getByTestId('chart-joint-velocity')
    .locator('path[data-series="Pata delantera derecha"]');
  const beforeVelocity = await velocity.getAttribute('d');
  await page.getByRole('combobox', { name: 'Patrón de marcha' }).selectOption('walk');
  await expect(velocity).not.toHaveAttribute('d', beforeVelocity ?? '');

  const response = page
    .getByTestId('chart-frequency-response')
    .locator('path[data-series="Magnitud IIR"]');
  const beforeCutoff = await response.getAttribute('d');
  await page.getByRole('slider', { name: 'Frecuencia de corte del filtro IIR' }).fill('6');
  await expect(response).not.toHaveAttribute('d', beforeCutoff ?? '');
  await expect(page.getByText('IIR pasa bajas · fc 6.0 Hz · fs 50 Hz')).toBeVisible();
  await expect(page.getByText(/No representan mediciones/)).toBeVisible();
});

test('Studio analytical charts fit a mobile viewport', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByTestId('chart-joint-acceleration')).toBeVisible();
  const widths = await page.evaluate(() => ({
    viewport: innerWidth,
    document: document.documentElement.scrollWidth,
  }));
  expect(widths.document).toBeLessThanOrEqual(widths.viewport);
});

test('provisional quadruped illustration stays inside a mobile Home viewport', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  const avatar = page.getByTestId('ewok-v2-avatar').first();
  const box = await avatar.boundingBox();
  expect(box).not.toBeNull();
  expect(box!.x).toBeGreaterThanOrEqual(0);
  expect(box!.x + box!.width).toBeLessThanOrEqual(390);
  await expect(avatar.locator('.passive-knee')).toHaveCount(4);
  await expect(page.getByText('SIMULACIÓN').first()).toBeVisible();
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

test('electrical map switches connection layers and calculates an entered current budget', async ({
  page,
}) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Diagnostics', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Mapa eléctrico' })).toBeVisible();
  await expect(page.getByRole('tab', { name: 'Señales' })).toHaveAttribute('aria-selected', 'true');
  await expect(page.getByRole('button', { name: /KL25 PTE0 \/ UART1_TX/ })).toBeVisible();
  await page.getByRole('tab', { name: 'Alimentación' }).click();
  await expect(page.getByRole('button', { name: /Fuente 5 V externa/ })).toBeVisible();
  await page.getByRole('tab', { name: 'Tierra común' }).click();
  await expect(page.getByRole('button', { name: /GND de lógica/ })).toBeVisible();
  await page.getByRole('tab', { name: 'Señales' }).click();
  const budget = page.locator('.current-budget output');
  await expect(budget).toContainText('—');
  await expect(budget).not.toContainText('0 mA');
  const servoBudget = page.getByRole('spinbutton', { name: 'Corriente pico por SG90 en mA' });
  await servoBudget.fill('400');
  await page.getByRole('spinbutton', { name: 'Corriente pico lógica en mA' }).fill('250');
  await page.getByRole('spinbutton', { name: 'Margen eléctrico en porcentaje' }).fill('25');
  await expect(budget).toContainText('2813 mA');
  await expect(page.getByText('No alimentar los cinco servos desde la KL25Z.')).toBeVisible();
});

test('mobile layout has no horizontal overflow', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  await page.getByRole('button', { name: 'Diagnostics', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Mapa eléctrico' })).toBeVisible();
  const widths = await page.evaluate(() => ({
    viewport: innerWidth,
    document: document.documentElement.scrollWidth,
  }));
  expect(widths.document).toBeLessThanOrEqual(widths.viewport);
});
