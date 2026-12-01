import { useMemo, useState } from 'react';
import { Cable, CircleAlert, Cpu, Radio, Waves, Zap } from 'lucide-react';

type Layer = 'signal' | 'power' | 'ground';

const connections = [
  {
    id: 'uart-tx',
    from: 'KL25 PTE0 / UART1_TX · J2-18',
    to: 'ESP32 UART RX · pin by board variant',
    layer: 'signal' as Layer,
  },
  {
    id: 'uart-rx',
    from: 'KL25 PTE1 / UART1_RX · J2-20',
    to: 'ESP32 UART TX · pin by board variant',
    layer: 'signal' as Layer,
  },
  {
    id: 'leg-1',
    from: 'KL25 PTE29 / TPM0_CH2 · J10-9',
    to: 'SG90 · pata 1 señal',
    layer: 'signal' as Layer,
  },
  {
    id: 'leg-2',
    from: 'KL25 PTE30 / TPM0_CH3 · J10-11',
    to: 'SG90 · pata 2 señal',
    layer: 'signal' as Layer,
  },
  {
    id: 'leg-3',
    from: 'KL25 PTE31 / TPM0_CH4 · J2-13',
    to: 'SG90 · pata 3 señal',
    layer: 'signal' as Layer,
  },
  {
    id: 'leg-4',
    from: 'KL25 PTD5 / TPM0_CH5 · J2-4',
    to: 'SG90 · pata 4 señal',
    layer: 'signal' as Layer,
  },
  {
    id: 'head',
    from: 'KL25 PTE21 / TPM1_CH1 · J10-3',
    to: 'SG90 · cabeza señal',
    layer: 'signal' as Layer,
  },
  {
    id: 'oled-scl',
    from: 'KL25 PTC10 / I2C1_SCL · J1-13',
    to: 'OLED SCL',
    layer: 'signal' as Layer,
  },
  {
    id: 'oled-sda',
    from: 'KL25 PTC11 / I2C1_SDA · J1-15',
    to: 'OLED SDA',
    layer: 'signal' as Layer,
  },
  {
    id: 'servo-vcc',
    from: 'Fuente 5 V externa, dimensionada tras medir picos',
    to: '5 × SG90 V+',
    layer: 'power' as Layer,
  },
  {
    id: 'logic-vcc',
    from: 'Fuente lógica regulada · 3V3 según placa',
    to: 'KL25 + ESP32 + OLED',
    layer: 'power' as Layer,
  },
  {
    id: 'common-ground',
    from: 'GND de lógica y fuente de servos',
    to: 'Tierra común en punto de distribución',
    layer: 'ground' as Layer,
  },
];

export function ElectricalDiagram() {
  const [layer, setLayer] = useState<Layer>('signal');
  const [servoPeakMa, setServoPeakMa] = useState('');
  const [logicPeakMa, setLogicPeakMa] = useState('');
  const [marginPercent, setMarginPercent] = useState('');
  const [selectedConnection, setSelectedConnection] = useState('');
  const total = useMemo(() => {
    if (!servoPeakMa.trim() || !logicPeakMa.trim() || !marginPercent.trim()) return null;
    const servo = Number(servoPeakMa);
    const logic = Number(logicPeakMa);
    const margin = Number(marginPercent);
    if (![servo, logic, margin].every(Number.isFinite) || servo < 0 || logic < 0 || margin < 0)
      return null;
    return Math.ceil((servo * 5 + logic) * (1 + margin / 100));
  }, [servoPeakMa, logicPeakMa, marginPercent]);
  const shown = connections.filter((item) => item.layer === layer);

  return (
    <section className="electrical-card" aria-labelledby="electrical-title">
      <div className="card-title electrical-heading">
        <div>
          <span className="eyebrow">REFERENCIA TÉCNICA · SIN CABLEADO VALIDADO</span>
          <h3 id="electrical-title">Mapa eléctrico</h3>
          <p>Selecciona una capa o conexión para inspeccionar sus señales.</p>
        </div>
        <span className="sim-pill">
          <span /> DISEÑO PRELIMINAR
        </span>
      </div>
      <div className="electrical-tabs" role="tablist" aria-label="Capa del diagrama">
        {(
          [
            ['signal', 'Señales', Cable],
            ['power', 'Alimentación', Zap],
            ['ground', 'Tierra común', Waves],
          ] as const
        ).map(([id, label, Icon]) => (
          <button
            key={id}
            role="tab"
            aria-selected={layer === id}
            className={layer === id ? 'active' : ''}
            onClick={() => {
              setLayer(id);
              setSelectedConnection('');
            }}
          >
            <Icon size={15} /> {label}
          </button>
        ))}
      </div>
      <div className="wiring-layout">
        <div className="wiring-nodes" aria-label="Bloques del sistema">
          <div className="wiring-node">
            <Cpu />
            <b>NXP FRDM-KL25Z</b>
            <small>control · PWM · UART · I²C</small>
          </div>
          <div className="wiring-node">
            <Radio />
            <b>ESP32 clásico</b>
            <small>Wi-Fi · puente UART</small>
          </div>
          <div className="wiring-node">
            <Waves />
            <b>OLED 128 × 64</b>
            <small>I²C monocromática</small>
          </div>
          <div className="wiring-node servo-node">
            <Zap />
            <b>5 × SG90</b>
            <small>4 patas + giro de cabeza</small>
          </div>
        </div>
        <div className="connection-list" role="tabpanel" aria-label={`Conexiones: ${layer}`}>
          {shown.map((item) => (
            <button
              key={item.id}
              className={`connection-row ${selectedConnection === item.id ? 'selected' : ''} ${item.layer}`}
              aria-pressed={selectedConnection === item.id}
              onClick={() => setSelectedConnection(selectedConnection === item.id ? '' : item.id)}
            >
              <span>{item.from}</span>
              <i aria-hidden="true" />
              <span>{item.to}</span>
            </button>
          ))}
        </div>
      </div>
      <div className="current-budget">
        <div>
          <span className="eyebrow">PRESUPUESTO DE CORRIENTE</span>
          <p>
            Usa la corriente pico/bloqueo de la ficha del lote de servos y mide la carga lógica
            real.
          </p>
        </div>
        <label>
          SG90 · mA por unidad
          <input
            aria-label="Corriente pico por SG90 en mA"
            inputMode="decimal"
            type="number"
            min="0"
            value={servoPeakMa}
            onChange={(e) => setServoPeakMa(e.target.value)}
            placeholder="Sin dato"
          />
        </label>
        <label>
          Lógica · mA
          <input
            aria-label="Corriente pico lógica en mA"
            inputMode="decimal"
            type="number"
            min="0"
            value={logicPeakMa}
            onChange={(e) => setLogicPeakMa(e.target.value)}
            placeholder="Sin dato"
          />
        </label>
        <label>
          Margen · %
          <input
            aria-label="Margen eléctrico en porcentaje"
            inputMode="decimal"
            type="number"
            min="0"
            value={marginPercent}
            onChange={(e) => setMarginPercent(e.target.value)}
            placeholder="Definir"
          />
        </label>
        <output aria-live="polite">
          <b>{total === null ? '—' : `${total} mA`}</b>
          <small>estimación introducida · no dimensiona la fuente sin medición</small>
        </output>
      </div>
      <div className="electrical-warning">
        <CircleAlert size={18} />
        <div>
          <b>No alimentar los cinco servos desde la KL25Z.</b>
          <span>
            Los picos simultáneos pueden superar una fuente rotulada 5 V / 3 A. Dimensiona fuente,
            cableado, protección y desacoplo con mediciones del conjunto real. Une GND de lógica y
            servos. Confirma niveles de señal, pinout de la variante ESP32 y pull-ups I²C antes de
            conectar.
          </span>
        </div>
      </div>
    </section>
  );
}
