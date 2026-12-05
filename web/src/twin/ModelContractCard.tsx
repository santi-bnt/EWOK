import { Box } from 'lucide-react';
import { EWOK_V2_MODEL_MANIFEST } from './ewokV2Manifest';

const activeCount = EWOK_V2_MODEL_MANIFEST.joints.filter((joint) => joint.role === 'active').length;
const passiveCount = EWOK_V2_MODEL_MANIFEST.joints.filter(
  (joint) => joint.role === 'passive',
).length;
const { x, y, z } = EWOK_V2_MODEL_MANIFEST.dimensionsM;
const dimensionsMm = `${(x * 1000).toFixed(1)} × ${(y * 1000).toFixed(1)} × ${(z * 1000).toFixed(1)} mm`;

export function ModelContractCard() {
  return (
    <section className="model-contract-card" aria-labelledby="model-contract-title">
      <span className="model-contract-icon">
        <Box size={17} />
      </span>
      <div>
        <span className="eyebrow">GEMELO EWOK V2.2</span>
        <h3 id="model-contract-title">Contrato de articulaciones</h3>
        <p>
          {activeCount} activas · {passiveCount} pasivas estimadas ·{' '}
          {EWOK_V2_MODEL_MANIFEST.joints.length} nodos declarados
        </p>
      </div>
      <span className="model-contract-state">GLB cargado</span>
      <small>
        Dimensiones del manifiesto X × Y × Z: {dimensionsMm}. Ejes y límites son referencias
        visuales; rodillas estimadas desde neutral 35°. No son cotas de fabricación ni calibración,
        y esta simulación no habilita movimiento físico.
      </small>
    </section>
  );
}
