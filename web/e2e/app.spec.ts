import { expect, test } from '@playwright/test';

async function selectOriginal(page: import('@playwright/test').Page) {
  await page
    .getByRole('combobox', { name: 'Seleccionar variante EWOK' })
    .selectOption('original-v2.2');
}

test('Mini V3 is the default and never loads the Original V2.2 CAD', async ({ page }) => {
  const modelRequests: string[] = [];
  page.on('request', (request) => modelRequests.push(request.url()));
  await page.goto('/');
  await expect(page.getByRole('combobox', { name: 'Seleccionar variante EWOK' })).toHaveValue(
    'mini-v3',
  );
  await expect(page.getByText('MINI V3 EN DESARROLLO', { exact: false }).first()).toBeVisible();
  await expect(page.getByTestId('mini-model-pending')).toContainText(
    'CAD y su manifiesto originales',
  );
  await expect(page.getByTestId('mini-model-pending')).toContainText(
    'Sin geometría, dimensiones ni límites',
  );
  await expect(page.getByTestId('ewok-v2-twin')).toHaveCount(0);
  await page.setViewportSize({ width: 390, height: 844 });
  const modelBottom = await page
    .getByTestId('mini-model-pending')
    .evaluate((element) => element.getBoundingClientRect().bottom);
  const statusTop = await page
    .locator('.hero-bottom')
    .evaluate((element) => element.getBoundingClientRect().top);
  expect(modelBottom).toBeLessThanOrEqual(statusTop);
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByTestId('mini-studio-pending')).toContainText(
    'El firmware compila el núcleo C compartido',
  );
  await expect(page.getByRole('slider', { name: 'Pata delantera izquierda' })).toHaveCount(0);
  await page.getByRole('button', { name: 'Diagnostics', exact: true }).click();
  await expect(page.getByTestId('mini-electrical-pending')).toContainText('No se asignan GPIO');
  expect(modelRequests.some((url) => url.endsWith('/models/ewok-v2.glb'))).toBe(false);
});

test('variant selection persists and changing variants clears simulated ARM', async ({ page }) => {
  await page.goto('/');
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await page.getByRole('switch', { name: 'Cambiar armado simulado' }).click();
  await page
    .getByRole('combobox', { name: 'Seleccionar variante EWOK' })
    .selectOption('original-v2.2');
  await expect(page.getByRole('switch', { name: 'Cambiar armado simulado' })).toHaveAttribute(
    'aria-checked',
    'false',
  );
  await expect(page.getByRole('combobox', { name: 'Seleccionar variante EWOK' })).toHaveValue(
    'original-v2.2',
  );
  await page.reload();
  await expect(page.getByRole('combobox', { name: 'Seleccionar variante EWOK' })).toHaveValue(
    'original-v2.2',
  );
});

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

test('Home loads the supplied nine-pivot V2 GLB and updates its OLED expression', async ({
  page,
}) => {
  await page.goto('/');
  await selectOriginal(page);
  const twin = page.getByTestId('ewok-v2-twin').first();
  await expect(twin).toHaveAttribute('data-joints', '9');
  await expect(twin).toHaveAttribute('data-loaded-joints', '9');
  await expect(twin).toHaveAttribute('data-model-version', '2.2');
  await expect(twin).toHaveAttribute('data-neutral-knee-deg', '35');
  await expect(twin).toHaveAttribute('data-rotation-convention', 'delta-from-exported-neutral');
  await expect(twin).toHaveAttribute('data-head-assembly-valid', 'true');
  await expect(twin.locator('canvas')).toBeVisible();
  await expect(twin).toHaveAttribute('data-expression', 'Feliz');
  const modelResponse = await page.request.get('/models/ewok-v2.glb');
  expect(modelResponse.ok()).toBeTruthy();
  expect(modelResponse.headers()['content-type']).toContain('model/gltf-binary');
  await expect(page.getByText('Modelo EWOK Original V2.2 · simulación')).toBeVisible();
  await page.getByRole('button', { name: 'Personality', exact: true }).click();
  await page.getByRole('button', { name: 'Triste', exact: true }).click();
  await page.getByRole('button', { name: 'Home', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute(
    'data-expression',
    'Triste',
  );
});

test('STOP clears simulated arming and reports the stop', async ({ page }) => {
  await page.goto('/');
  await selectOriginal(page);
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
  await selectOriginal(page);
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await page.getByRole('button', { name: 'Avanzar' }).click();
  await expect(page.getByRole('status')).toContainText('Arma EWOK en Play');
  await page.getByRole('switch', { name: 'Cambiar armado simulado' }).click();
  await page.getByRole('button', { name: 'Avanzar' }).click();
  await expect(page.getByRole('status')).toContainText('Caminar · solo simulación');
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute('data-walking', 'true');
  await page.getByRole('button', { name: 'STOP' }).click();
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute('data-walking', 'false');
  await expect(page.getByRole('switch', { name: 'Cambiar armado simulado' })).toHaveAttribute(
    'aria-checked',
    'false',
  );
});

test('voice gaze commands move the simulated head and require arming', async ({ page }) => {
  await page.goto('/');
  await selectOriginal(page);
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

test('Studio controls nine model pivots and updates the analytical charts', async ({ page }) => {
  await page.goto('/');
  await selectOriginal(page);
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByText('179.3 × 167.7 × 147.2 mm')).toBeVisible();
  const hip = page.getByRole('slider', { name: 'Pata delantera izquierda' });
  await expect(hip).toHaveAttribute('min', '-15');
  await expect(hip).toHaveAttribute('max', '15');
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
  await expect(page.getByTestId('ewok-v2-twin')).toHaveAttribute('data-loaded-joints', '9');
  const knee = page.getByRole('slider', { name: 'Rodilla delantera izquierda' });
  await expect(knee).toHaveAttribute('min', '15');
  await expect(knee).toHaveAttribute('max', '65');
  await expect(knee).toHaveValue('35');
  await knee.fill('40');
  await expect(page.getByText('40° estimados')).toBeVisible();
  await expect(page.getByTestId('ewok-v2-twin')).toHaveAttribute('data-joints', '9');
  await expect(
    page.getByText('5 activas · 4 pasivas estimadas · 9 nodos declarados'),
  ).toBeVisible();
  await expect(page.getByText('GLB cargado')).toBeVisible();

  const references = page
    .getByTestId('chart-angular-references')
    .locator('path[data-series="Pata delantera izquierda"]');
  const beforeAmplitude = await references.getAttribute('d');
  await page.getByRole('slider', { name: 'Amplitud de marcha' }).fill('14');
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
  await selectOriginal(page);
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByTestId('chart-joint-acceleration')).toBeVisible();
  const widths = await page.evaluate(() => ({
    viewport: innerWidth,
    document: document.documentElement.scrollWidth,
  }));
  expect(widths.document).toBeLessThanOrEqual(widths.viewport);
});

test('3D twin stays inside a mobile Home viewport', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  await selectOriginal(page);
  const twin = page.getByTestId('ewok-v2-twin').first();
  const box = await twin.boundingBox();
  expect(box).not.toBeNull();
  expect(box!.x).toBeGreaterThanOrEqual(0);
  expect(box!.x + box!.width).toBeLessThanOrEqual(390);
  await expect(twin).toHaveAttribute('data-loaded-joints', '9');
  await expect(page.getByRole('combobox', { name: 'Seleccionar variante EWOK' })).toHaveValue(
    'original-v2.2',
  );
});

test('captures Home, Play and Studio model views on desktop and mobile', async ({ page }) => {
  await page.setViewportSize({ width: 1440, height: 1000 });
  await page.goto('/');
  await selectOriginal(page);
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-home-desktop.png', fullPage: true });

  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/');
  await selectOriginal(page);
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-home-mobile.png', fullPage: true });

  await page.setViewportSize({ width: 1440, height: 1000 });
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-twin').last()).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-play-desktop.png', fullPage: true });

  await page.setViewportSize({ width: 390, height: 844 });
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-twin')).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-studio-mobile.png', fullPage: true });

  await page.setViewportSize({ width: 1440, height: 1000 });
  await page.goto('/');
  await expect(page.getByTestId('ewok-v2-twin').first()).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-home-desktop.png', fullPage: true });
  await page.getByRole('button', { name: 'Play', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-twin').last()).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-play-mobile.png', fullPage: true });

  await page.setViewportSize({ width: 1440, height: 1000 });
  await page.getByRole('button', { name: 'Studio', exact: true }).click();
  await expect(page.getByTestId('ewok-v2-twin')).toHaveAttribute('data-loaded-joints', '9');
  await page.screenshot({ path: '../artifacts/ewok-v2-studio-desktop.png', fullPage: true });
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
  await selectOriginal(page);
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
  await selectOriginal(page);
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
  await selectOriginal(page);
  await page.getByRole('button', { name: 'Diagnostics', exact: true }).click();
  await expect(page.getByRole('heading', { name: 'Mapa eléctrico' })).toBeVisible();
  const widths = await page.evaluate(() => ({
    viewport: innerWidth,
    document: document.documentElement.scrollWidth,
  }));
  expect(widths.document).toBeLessThanOrEqual(widths.viewport);
});
