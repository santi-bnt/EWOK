export type EwokVariantId = 'mini-v3' | 'original-v2.2';

export const EWOK_VARIANTS = {
  'mini-v3': {
    id: 'mini-v3',
    name: 'EWOK Mini',
    version: 'V3',
    role: 'principal',
    lifecycle: 'in-development',
    controller: 'ESP32 único',
    servos: 5,
    passiveKnees: 4,
    display: 'OLED blanca · 0.96 in · 128×64',
    power: 'USB-C',
    modelPath: null,
    manifestPath: null,
    firmwarePath: 'firmware/esp32-mini',
  },
  'original-v2.2': {
    id: 'original-v2.2',
    name: 'EWOK Original',
    version: 'V2.2',
    role: 'adicional',
    lifecycle: 'available-simulation',
    controller: 'FRDM-KL25Z + ESP32',
    servos: 5,
    passiveKnees: 4,
    display: 'OLED · 128×64',
    power: 'USB-C',
    modelPath: '/models/ewok-v2.glb',
    manifestPath: '/ewok-v2.manifest.json',
    firmwarePath: 'firmware/kl25 + firmware/esp32',
  },
} as const;

export const DEFAULT_EWOK_VARIANT: EwokVariantId = 'mini-v3';
