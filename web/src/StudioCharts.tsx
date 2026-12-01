import {
  gaitPhaseOffsets,
  gaitReferences,
  OnePoleLowPass,
  type JointTargets,
} from '../../packages/control/src';

type Gait = 'trot' | 'walk';
type Series = { label: string; values: number[]; color: string; xValues?: number[] };

const sampleRateHz = 50;
const sampleCount = 101;
const durationSeconds = (sampleCount - 1) / sampleRateHz;
const jointLabels = [
  'Pata delantera izquierda',
  'Pata delantera derecha',
  'Pata trasera izquierda',
  'Pata trasera derecha',
  'Cabeza',
];
const jointColors = ['#b86e4b', '#d69a79', '#93563a', '#b58b6e', '#6e6258'];

function filterStepResponse(amplitude: number, cutoffHz: number): Series[] {
  const lowPass = new OnePoleLowPass(sampleRateHz, cutoffHz);
  lowPass.reset(0);
  const stepIndex = Math.round((durationSeconds / 4) * sampleRateHz);
  const input: number[] = [];
  const output: number[] = [];
  for (let i = 0; i < sampleCount; i++) {
    const value = i < stepIndex ? 0 : amplitude;
    input.push(value);
    output.push(lowPass.update(value));
  }
  return [
    { label: 'Entrada escalón', values: input, color: '#b86e4b' },
    { label: 'Respuesta IIR', values: output, color: '#d69a79' },
  ];
}

function filterFrequencyResponse(cutoffHz: number): Series[] {
  const lowPass = new OnePoleLowPass(sampleRateHz, cutoffHz);
  const pole = lowPass.coefficient;
  const alpha = 1 - pole;
  const values: number[] = [];
  const frequencies: number[] = [];
  const minFrequency = sampleRateHz / 200;
  const nyquist = sampleRateHz / 2;
  for (let i = 0; i < sampleCount; i++) {
    const ratio = i / (sampleCount - 1);
    const frequency = minFrequency * (nyquist / minFrequency) ** ratio;
    const omega = (2 * Math.PI * frequency) / sampleRateHz;
    const magnitude = alpha / Math.sqrt(1 + pole * pole - 2 * pole * Math.cos(omega));
    frequencies.push(frequency);
    values.push(20 * Math.log10(magnitude));
  }
  return [{ label: 'Magnitud IIR', values, color: '#b86e4b', xValues: frequencies }];
}

function gaitSeries(
  amplitude: number,
  frequencyHz: number,
  gait: Gait,
  centers: readonly number[],
): { references: Series[]; velocities: Series[]; accelerations: Series[] } {
  const pattern = gait === 'trot' ? 'diagonal' : 'sequential';
  const offsets = gaitPhaseOffsets(pattern);
  const angularFrequency = 2 * Math.PI * frequencyHz;
  const references = jointLabels.map((label, joint) => ({
    label,
    values: [] as number[],
    color: jointColors[joint],
  }));
  const velocities = jointLabels.map((label, joint) => ({
    label,
    values: [] as number[],
    color: jointColors[joint],
  }));
  const accelerations = jointLabels.map((label, joint) => ({
    label,
    values: [] as number[],
    color: jointColors[joint],
  }));

  for (let i = 0; i < sampleCount; i++) {
    const time = i / sampleRateHz;
    const phase = angularFrequency * time;
    const gait = gaitReferences(phase, amplitude, offsets, 0);
    const offsetsByJoint = [offsets[0], offsets[1], offsets[2], offsets[3], 0];
    const gaitPositions = [gait.frontLeft, gait.frontRight, gait.rearLeft, gait.rearRight, 0];
    for (let joint = 0; joint < jointLabels.length; joint++) {
      const offset = offsetsByJoint[joint];
      const moving = joint < 4;
      const phaseJoint = phase + offset;
      references[joint].values.push(centers[joint] + gaitPositions[joint]);
      velocities[joint].values.push(
        moving ? amplitude * angularFrequency * Math.cos(phaseJoint) : 0,
      );
      accelerations[joint].values.push(
        moving ? -amplitude * angularFrequency * angularFrequency * Math.sin(phaseJoint) : 0,
      );
    }
  }
  return { references, velocities, accelerations };
}

function makePath(
  values: number[],
  xValues: number[] | undefined,
  min: number,
  max: number,
  logarithmicX: boolean,
) {
  const left = 48;
  const right = 508;
  const top = 13;
  const bottom = 146;
  const xMin = xValues?.[0] ?? 0;
  const xMax = xValues?.[xValues.length - 1] ?? values.length - 1;
  return values
    .map((value, index) => {
      const fraction = xValues
        ? logarithmicX
          ? Math.log(xValues[index] / xMin) / Math.log(xMax / xMin)
          : (xValues[index] - xMin) / (xMax - xMin)
        : index / Math.max(1, values.length - 1);
      const x = left + fraction * (right - left);
      const y = bottom - ((value - min) / (max - min || 1)) * (bottom - top);
      return `${index === 0 ? 'M' : 'L'}${x.toFixed(2)} ${y.toFixed(2)}`;
    })
    .join(' ');
}

function Chart({
  id,
  title,
  description,
  series,
  xValues,
  xTicks,
  yUnit,
  logarithmicX = false,
}: {
  id: string;
  title: string;
  description: string;
  series: Series[];
  xValues?: number[];
  xTicks: { value: number; label: string }[];
  yUnit: string;
  logarithmicX?: boolean;
}) {
  const allValues = series.flatMap((item) => item.values);
  const min = Math.min(...allValues);
  const max = Math.max(...allValues);
  const span = Math.max(max - min, 1e-9);
  const pad = span * 0.12;
  const low = min - pad;
  const high = max + pad;
  const left = 48;
  const right = 508;
  const top = 13;
  const bottom = 146;
  const xMin = xValues?.[0] ?? 0;
  const xMax = xValues?.[xValues.length - 1] ?? durationSeconds;
  const xAt = (value: number) => {
    const fraction = xValues
      ? logarithmicX
        ? Math.log(value / xMin) / Math.log(xMax / xMin)
        : (value - xMin) / (xMax - xMin)
      : value / durationSeconds;
    return left + fraction * (right - left);
  };

  return (
    <section className="studio-chart-card" data-testid={`chart-${id}`}>
      <div className="studio-chart-heading">
        <h4>{title}</h4>
        <span>{description}</span>
      </div>
      <svg viewBox="0 0 520 180" role="img" aria-label={title} className="studio-chart-svg">
        {[0, 1, 2, 3].map((tick) => {
          const y = top + ((bottom - top) * tick) / 3;
          const value = high - ((high - low) * tick) / 3;
          return (
            <g key={tick}>
              <line x1={left} x2={right} y1={y} y2={y} className="chart-gridline" />
              <text x={left - 7} y={y + 3} textAnchor="end" className="chart-axis-label">
                {value.toFixed(Math.abs(value) < 10 ? 1 : 0)}
              </text>
            </g>
          );
        })}
        {xTicks.map((tick) => (
          <g key={`${tick.value}-${tick.label}`}>
            <line
              x1={xAt(tick.value)}
              x2={xAt(tick.value)}
              y1={top}
              y2={bottom}
              className="chart-gridline vertical"
            />
            <text
              x={xAt(tick.value)}
              y={bottom + 16}
              textAnchor="middle"
              className="chart-axis-label"
            >
              {tick.label}
            </text>
          </g>
        ))}
        {series.map((item) => (
          <path
            key={item.label}
            d={makePath(item.values, xValues, low, high, logarithmicX)}
            fill="none"
            stroke={item.color}
            strokeWidth="2"
            strokeLinecap="round"
            strokeLinejoin="round"
            data-series={item.label}
          />
        ))}
        <text x={left} y={174} className="chart-axis-label">
          Tiempo · s
        </text>
        <text x={right} y={174} textAnchor="end" className="chart-axis-label">
          {yUnit}
        </text>
      </svg>
      <div className="studio-chart-legend">
        {series.map((item) => (
          <span key={item.label}>
            <i style={{ backgroundColor: item.color }} />
            {item.label}
          </span>
        ))}
      </div>
    </section>
  );
}

export function StudioCharts({
  amplitude,
  frequency,
  gait,
  cutoff,
  centers,
}: {
  amplitude: number;
  frequency: number;
  gait: Gait;
  cutoff: number;
  centers: JointTargets;
}) {
  const step = filterStepResponse(amplitude, cutoff);
  const response = filterFrequencyResponse(cutoff)[0];
  const modeled = gaitSeries(amplitude, frequency, gait, [
    centers.frontLeft,
    centers.frontRight,
    centers.rearLeft,
    centers.rearRight,
    centers.head,
  ]);
  const seconds = [0, 0.5, 1, 1.5, 2];
  const timeTicks = seconds.map((value) => ({ value, label: value.toFixed(1) }));
  const frequencyTicks = [0.25, 1, 5, 12.5, 25].map((value) => ({
    value,
    label: value === 25 ? 'Nyquist' : String(value),
  }));

  return (
    <div className="studio-charts" aria-label="Gráficas derivadas del núcleo de control">
      <Chart
        id="time-response"
        title="Respuesta temporal del filtro"
        description={`Escalón de ${amplitude}° · ${cutoff.toFixed(1)} Hz · fs ${sampleRateHz} Hz`}
        series={step}
        xTicks={timeTicks}
        yUnit="Ángulo · °"
      />
      <Chart
        id="frequency-response"
        title="Respuesta frecuencial"
        description={`IIR pasa bajas · fc ${cutoff.toFixed(1)} Hz · fs ${sampleRateHz} Hz`}
        series={[response]}
        xValues={response.xValues}
        xTicks={frequencyTicks}
        yUnit="Magnitud · dB"
        logarithmicX
      />
      <Chart
        id="angular-references"
        title="Referencias angulares"
        description={`${gait === 'trot' ? 'Pares diagonales' : 'Fases secuenciales'} · ${frequency.toFixed(1)} Hz`}
        series={modeled.references}
        xTicks={timeTicks}
        yUnit="Consigna · °"
      />
      <Chart
        id="joint-velocity"
        title="Velocidad ordenada"
        description="Derivada analítica del generador sinusoidal"
        series={modeled.velocities}
        xTicks={timeTicks}
        yUnit="°/s"
      />
      <Chart
        id="joint-acceleration"
        title="Aceleración ordenada"
        description="Segunda derivada analítica del generador sinusoidal"
        series={modeled.accelerations}
        xTicks={timeTicks}
        yUnit="°/s²"
      />
      <p className="studio-chart-note">
        Señales calculadas para simulación. No representan mediciones, respuesta real de los SG90 ni
        locomoción validada. El filtro se grafica como análisis; no se aplica en cascada a las
        referencias de marcha.
      </p>
    </div>
  );
}
