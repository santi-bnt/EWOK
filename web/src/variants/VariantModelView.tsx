import React from 'react';
import { Box, Cpu, Footprints, Monitor } from 'lucide-react';
import type { EwokVariantId } from './profiles';

const EwokTwin = React.lazy(() =>
  import('../twin/EwokTwin').then((module) => ({ default: module.EwokTwin })),
);

type TwinProps = React.ComponentProps<typeof EwokTwin>;

export function VariantModelView({ variant, ...props }: TwinProps & { variant: EwokVariantId }) {
  if (variant === 'original-v2.2') {
    return (
      <React.Suspense
        fallback={
          <div className={`twin-fallback ${props.className ?? ''}`} role="status">
            Cargando EWOK Original V2.2…
          </div>
        }
      >
        <EwokTwin {...props} />
      </React.Suspense>
    );
  }

  return (
    <div
      className={`mini-model-pending ${props.className ?? ''}`}
      data-testid="mini-model-pending"
      data-variant="mini-v3"
      role="status"
    >
      <div className="mini-model-icon">
        <Box size={24} />
      </div>
      <span className="eyebrow">EWOK MINI · V3</span>
      <h3>Gemelo digital en desarrollo</h3>
      <p>El espacio 3D aparecerá cuando se integre el CAD y su manifiesto originales.</p>
      <div className="mini-specs">
        <span>
          <Cpu size={14} /> ESP32 único
        </span>
        <span>
          <Footprints size={14} /> 5 SG90 · 4 rodillas pasivas
        </span>
        <span>
          <Monitor size={14} /> OLED blanca 128×64
        </span>
      </div>
      <small>Sin geometría, dimensiones ni límites de articulación asumidos.</small>
    </div>
  );
}
