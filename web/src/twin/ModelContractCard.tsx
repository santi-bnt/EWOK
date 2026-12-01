import { Box } from 'lucide-react';
import { EWOK_V2_MODEL_MANIFEST } from './ewokV2Manifest';

const activeCount = EWOK_V2_MODEL_MANIFEST.joints.filter((joint) => joint.role === 'active').length;
const passiveCount = EWOK_V2_MODEL_MANIFEST.joints.filter(
  (joint) => joint.role === 'passive',
).length;

export function ModelContractCard() {
  return (
    <section className="model-contract-card" aria-labelledby="model-contract-title">
      <span className="model-contract-icon">
        <Box size={17} />
      </span>
      <div>
        <span className="eyebrow">GEMELO EWOK V2</span>
        <h3 id="model-contract-title">Contrato de articulaciones</h3>
        <p>
          {activeCount} activas · {passiveCount} pasivas estimadas ·{' '}
          {EWOK_V2_MODEL_MANIFEST.joints.length} nodos declarados
        </p>
      </div>
      <span className="model-contract-state">GLB pendiente</span>
      <small>
        El avatar simplificado sigue en uso. Pivotes, ejes y límites visuales quedan sin definir
        hasta recibir el CAD aprobado.
      </small>
    </section>
  );
}
