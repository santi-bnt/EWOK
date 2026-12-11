import React, { useEffect, useRef, useState } from 'react';
import { createRoot } from 'react-dom/client';
import {
  Activity,
  AudioLines,
  Bot,
  Check,
  CircleHelp,
  CircleStop,
  Command,
  Cpu,
  Footprints,
  Gauge,
  Home,
  Moon,
  MoreHorizontal,
  MoveUpRight,
  Network,
  Radio,
  Settings,
  ShieldCheck,
  Sparkles,
  Sun,
  Waves,
  Wifi,
  Zap,
} from 'lucide-react';
import './style.css';
import { ElectricalDiagram } from './ElectricalDiagram';
import { StudioCharts } from './StudioCharts';
import { ModelContractCard } from './twin/ModelContractCard';
import { VariantModelView } from './variants/VariantModelView';
import { DEFAULT_EWOK_VARIANT, EWOK_VARIANTS, type EwokVariantId } from './variants/profiles';
import {
  clampJointDeltaDeg,
  EWOK_V2_CONTROL_ORDER,
  EWOK_V2_MODEL_MANIFEST,
  getJointVisualLimitsDeg,
} from './twin/ewokV2Manifest';

const kneeNeutralDeg = EWOK_V2_MODEL_MANIFEST.neutralPose.kneeDeg;
const kneeJointIds = EWOK_V2_CONTROL_ORDER.slice(5);
const kneeDeltaLimitsDeg = getJointVisualLimitsDeg(kneeJointIds[0]);
const maxHipVisualDeltaDeg = Math.min(
  ...EWOK_V2_CONTROL_ORDER.slice(0, 4).map((id) => getJointVisualLimitsDeg(id)[1]),
);
type Page = 'Home' | 'Play' | 'Personality' | 'Voice' | 'Studio' | 'Diagnostics' | 'Settings';
type SpeechRecognitionLike = {
  lang: string;
  interimResults: boolean;
  maxAlternatives: number;
  onresult: ((event: { results: ArrayLike<ArrayLike<{ transcript: string }>> }) => void) | null;
  onerror: (() => void) | null;
  onend: (() => void) | null;
  start: () => void;
  stop: () => void;
};
const nav: { label: Page; icon: React.ElementType }[] = [
  { label: 'Home', icon: Home },
  { label: 'Play', icon: Footprints },
  { label: 'Personality', icon: Sparkles },
  { label: 'Voice', icon: AudioLines },
  { label: 'Studio', icon: Waves },
  { label: 'Diagnostics', icon: Activity },
  { label: 'Settings', icon: Settings },
];
const faces = [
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
];
function App() {
  const [variant, setVariant] = useState<EwokVariantId>(() =>
    localStorage.getItem('ewok-variant') === 'original-v2.2'
      ? 'original-v2.2'
      : DEFAULT_EWOK_VARIANT,
  );
  const isOriginal = variant === 'original-v2.2';
  const activeProfile = EWOK_VARIANTS[variant];
  const [page, setPage] = useState<Page>('Home'),
    [themeMode, setThemeMode] = useState<'light' | 'dark' | 'auto'>(() => {
      const stored = localStorage.getItem('ewok-theme');
      return stored === 'dark' || stored === 'auto' ? stored : 'light';
    }),
    [expression, setExpression] = useState(
      () => localStorage.getItem('ewok-expression') || 'Feliz',
    ),
    [motion, setMotion] = useState('En reposo'),
    [armed, setArmed] = useState(false),
    [speed, setSpeed] = useState(42),
    [head, setHead] = useState(0),
    [voice, setVoice] = useState(false),
    [notice, setNotice] = useState(''),
    [logs, setLogs] = useState<string[]>([]);
  const [jointTargets, setJointTargets] = useState([0, 0, 0, 0, 0, 0, 0, 0, 0]),
    [amplitude, setAmplitude] = useState(Math.min(18, maxHipVisualDeltaDeg)),
    [frequency, setFrequency] = useState(0.8),
    [gait, setGait] = useState('trot'),
    [cutoff, setCutoff] = useState(3),
    [kneeCoupling, setKneeCoupling] = useState(0);
  const [simLinkDown, setSimLinkDown] = useState(false),
    [simCrcErrors, setSimCrcErrors] = useState(0),
    [simReconnects, setSimReconnects] = useState(0);
  const recognitionRef = useRef<SpeechRecognitionLike | null>(null);
  const noticeTimerRef = useRef<number | undefined>(undefined);
  const dark =
    themeMode === 'dark' ||
    (themeMode === 'auto' && window.matchMedia('(prefers-color-scheme: dark)').matches);
  useEffect(() => {
    const media = window.matchMedia('(prefers-color-scheme: dark)');
    const apply = () => {
      document.documentElement.dataset.theme =
        themeMode === 'auto' ? (media.matches ? 'dark' : 'light') : themeMode;
    };
    apply();
    localStorage.setItem('ewok-theme', themeMode);
    media.addEventListener('change', apply);
    return () => media.removeEventListener('change', apply);
  }, [themeMode]);
  useEffect(() => {
    localStorage.setItem('ewok-expression', expression);
  }, [expression]);
  useEffect(() => {
    localStorage.setItem('ewok-variant', variant);
  }, [variant]);
  function notify(message: string, durationMs = 2800) {
    if (noticeTimerRef.current !== undefined) window.clearTimeout(noticeTimerRef.current);
    setNotice(message);
    noticeTimerRef.current = window.setTimeout(() => {
      setNotice('');
      noticeTimerRef.current = undefined;
    }, durationMs);
  }
  useEffect(
    () => () => {
      if (noticeTimerRef.current !== undefined) window.clearTimeout(noticeTimerRef.current);
    },
    [],
  );
  function selectVariant(next: EwokVariantId) {
    setVariant(next);
    setArmed(false);
    setMotion('En reposo');
    setHead(0);
    setJointTargets([0, 0, 0, 0, 0, 0, 0, 0, 0]);
    notify('Variante actualizada · simulación desarmada', 2400);
  }
  function setJoint(index: number, value: number) {
    const jointId = EWOK_V2_CONTROL_ORDER[index];
    const deltaDeg = clampJointDeltaDeg(jointId, value);
    setJointTargets((previous) => previous.map((angle, i) => (i === index ? deltaDeg : angle)));
    if (index === 4 && isOriginal) setHead(deltaDeg);
  }
  function act(name: string) {
    setLogs((previous) =>
      [
        `${new Date().toLocaleTimeString('es-MX', { hour: '2-digit', minute: '2-digit', second: '2-digit' })} · ${name}`,
        ...previous,
      ].slice(0, 12),
    );
    if (name === 'STOP') {
      setMotion('Detenido');
      setArmed(false);
      notify('Parada simulada · desarmado');

      return;
    }
    const movement = [
      'Bailar',
      'Saludar',
      'Caminar',
      'Retroceder',
      'Girar a la izquierda',
      'Girar a la derecha',
      'Mirar a la izquierda',
      'Mirar a la derecha',
    ];
    if (movement.includes(name)) {
      if (!armed) {
        notify('Arma EWOK en Play para habilitar movimientos simulados', 3200);
        return;
      }
      if (name === 'Mirar a la izquierda') setJoint(4, -15);
      if (name === 'Mirar a la derecha') setJoint(4, 15);
      setMotion(name);
      notify(`${name} · solo simulación`);
    } else if (name === 'Dormir') {
      setExpression('Dormido');
      setMotion('En reposo');
    } else if (name === 'Despertar') {
      setExpression('Feliz');
      setMotion('En reposo');
    } else notify(`${name} · solo simulación`);
  }
  const header = (
    <header className="topbar">
      <div className="brand">
        <div className="brand-mark">
          <Bot size={19} />
        </div>
        <span>EWOK</span>
        <span className="brand-sep" />
        <small>PERSONAL ROBOT</small>
      </div>
      <div className="top-actions">
        <label className="variant-picker">
          <span className="sr-only">Seleccionar variante EWOK</span>
          <select
            aria-label="Seleccionar variante EWOK"
            data-testid="model-variant-select"
            value={variant}
            onChange={(event) => selectVariant(event.target.value as EwokVariantId)}
          >
            <option value="mini-v3">Mini V3 · principal</option>
            <option value="original-v2.2">Original V2.2</option>
          </select>
        </label>
        <span className="sim-pill">
          <span />
          {isOriginal ? 'SIMULACIÓN · ORIGINAL V2.2' : 'SIMULACIÓN · MINI V3 EN DESARROLLO'}
        </span>
        <button
          className="icon-button theme-toggle"
          aria-label="Cambiar tema"
          onClick={() => setThemeMode(dark ? 'light' : 'dark')}
        >
          {dark ? <Sun size={18} /> : <Moon size={18} />}
        </button>
        <span className="avatar" aria-label="Usuario">
          S
        </span>
      </div>
    </header>
  );
  const sidebar = (
    <aside className="sidebar">
      <div className="side-caption">TU EWOK</div>
      {nav.map(({ label, icon: Icon }) => (
        <button
          key={label}
          className={`nav-item ${page === label ? 'active' : ''}`}
          aria-label={label}
          aria-current={page === label ? 'page' : undefined}
          onClick={() => setPage(label)}
        >
          <Icon size={18} />
          <span>{label}</span>
          {label === 'Diagnostics' && <i className="nav-dot" />}
        </button>
      ))}
      <div className="side-bottom">
        <div className="connection-card">
          <div className="connection-icon">
            <Wifi size={17} />
          </div>
          <div>
            <b>Modo simulación</b>
            <small>Hardware desconectado</small>
          </div>
          <span className="online-dot" />
        </div>
        <div className="version">
          EWOK UI <span>0.1.0</span>
        </div>
      </div>
    </aside>
  );
  const pageHeading = (eyebrow: string, title: string, sub: string) => (
    <div className="page-heading">
      <div>
        <div className="eyebrow">{eyebrow}</div>
        <h1>{title}</h1>
        <p>{sub}</p>
      </div>
    </div>
  );
  const home = (
    <>
      {pageHeading(
        'DOMINGO, 29 DE NOVIEMBRE',
        'Hola, Santiago',
        'EWOK está listo para pasar un rato contigo.',
      )}
      <div className="hero-grid">
        <section className="hero-card">
          <div className="hero-copy">
            <div className="live-tag">
              <span />{' '}
              {isOriginal ? 'LISTO PARA JUGAR · SIMULACIÓN' : 'VERSIÓN PRINCIPAL · EN DESARROLLO'}
            </div>
            <h2>
              Un pequeño paso.
              <br />
              <em>Mucha personalidad.</em>
            </h2>
            <p>Tu compañero está aquí. ¿Qué hacemos hoy?</p>
            <div className="hero-actions">
              <button
                className="primary"
                onClick={() => {
                  setPage('Play');
                  act('Caminar');
                }}
              >
                <Footprints size={16} /> Jugar juntos
              </button>
              <button className="soft" onClick={() => setPage('Personality')}>
                <Sparkles size={16} /> Ver expresiones
              </button>
            </div>
          </div>
          <div className={isOriginal ? 'mascot-stage' : 'mascot-stage mascot-stage-mini'}>
            {isOriginal && (
              <>
                <div className="orb orb-one" />
                <div className="orb orb-two" />
              </>
            )}
            <VariantModelView
              variant={variant}
              expression={expression}
              jointTargetsDeg={jointTargets}
              walking={[
                'Caminar',
                'Retroceder',
                'Girar a la izquierda',
                'Girar a la derecha',
                'Bailar',
              ].includes(motion)}
              amplitudeDeg={amplitude}
              frequencyHz={frequency}
              gait={gait === 'trot' ? 'trot' : 'walk'}
              kneeCoupling={kneeCoupling}
              className="home-twin"
            />
            {isOriginal && (
              <div className="name-tag">
                <span className="tiny-spark">✦</span>
                <div>
                  <b>EWOK</b>
                  <small>
                    {expression} · {motion}
                  </small>
                </div>
                <small className="home-provisional-note">
                  Modelo EWOK Original V2.2 · simulación
                </small>
              </div>
            )}
          </div>
          <div className="hero-bottom">
            <div className="mini-status">
              <span className="status-icon">
                <Activity size={16} />
              </span>
              <div>
                <small>ESTADO</small>
                <b>{motion}</b>
              </div>
            </div>
            <div className="mini-status">
              <span className="status-icon">
                <Sparkles size={16} />
              </span>
              <div>
                <small>EXPRESIÓN</small>
                <b>{expression}</b>
              </div>
            </div>
            <span className="no-sensors">
              <ShieldCheck size={14} /> Sin sensores ambientales
            </span>
          </div>
        </section>
        <aside className="home-right">
          <div className="hello-card">
            <div className="hello-icon">
              <Sparkles size={18} />
            </div>
            <div>
              <b>Una pequeña sorpresa</b>
              <p>¿Le enseñamos un pasito de baile?</p>
              <button className="text-link" onClick={() => act('Bailar')}>
                Que empiece la música <MoveUpRight size={14} />
              </button>
            </div>
            <div className="sparkles-bg">✳</div>
          </div>
          <div className="quick-card">
            <div className="card-title">
              <div>
                <span className="eyebrow">ACCESO RÁPIDO</span>
                <h3>Un toque basta</h3>
              </div>
              <MoreHorizontal size={18} />
            </div>
            <div className="quick-actions">
              <button onClick={() => act('Saludar')}>
                <span className="quick-icon peach">✋</span>
                <b>Saludar</b>
                <small>Di hola</small>
              </button>
              <button onClick={() => act('Bailar')}>
                <span className="quick-icon lilac">♫</span>
                <b>Bailar</b>
                <small>Un poco de ritmo</small>
              </button>
              <button onClick={() => act('Dormir')}>
                <span className="quick-icon blue">☾</span>
                <b>Dormir</b>
                <small>Buenas noches</small>
              </button>
            </div>
          </div>
          <div className="connection-note">
            <span className="note-symbol">
              <CircleHelp size={17} />
            </span>
            <div>
              <b>Estás en modo simulación</b>
              <p>Los movimientos se muestran en pantalla. Ningún robot está conectado.</p>
            </div>
          </div>
        </aside>
      </div>
      <div className="below-grid">
        <section className="today-card">
          <div className="card-title">
            <div>
              <span className="eyebrow">SU PEQUEÑO MUNDO</span>
              <h3>Hoy con EWOK</h3>
            </div>
            <button className="text-link" onClick={() => setPage('Play')}>
              Ver todo <MoveUpRight size={14} />
            </button>
          </div>
          <div className="day-row">
            <div className="day-icon">☀</div>
            <div className="day-text">
              <b>Un día tranquilo</b>
              <small>Los mejores pasos empiezan despacio.</small>
            </div>
            <div className="day-time">AHORA</div>
          </div>
        </section>
        <section className="status-card">
          <div className="card-title">
            <div>
              <span className="eyebrow">TODO EN ORDEN</span>
              <h3>Estado de EWOK</h3>
            </div>
            <span className="safe-tag">
              <Check size={13} /> Seguro
            </span>
          </div>
          <div className="status-row">
            <span>
              <Cpu size={16} /> {activeProfile.controller}
            </span>
            <b>
              <i /> Simulado
            </b>
          </div>
          <div className="status-row">
            <span>
              <Network size={16} /> {isOriginal ? 'ESP32 · puente' : 'CAD / manifiesto'}
            </span>
            <b className="muted">{isOriginal ? 'Desconectado' : 'Pendiente'}</b>
          </div>
        </section>
      </div>
    </>
  );
  const play = (
    <>
      {pageHeading('MOMENTO DE JUGAR', 'A jugar', 'Movimientos suaves, siempre bajo tu control.')}
      <div className="play-grid">
        <section className="play-card">
          <div className="card-title">
            <div>
              <span className="eyebrow">MOVIMIENTO</span>
              <h3>¿Hacia dónde vamos?</h3>
            </div>
            <span className="sim-label">● SIMULACIÓN</span>
          </div>
          <div className="joystick-wrap">
            <div className="joystick">
              <button aria-label="Avanzar" onClick={() => act('Caminar')} className="joy-up">
                ⌃
              </button>
              <button
                aria-label="Retroceder"
                onClick={() => act('Retroceder')}
                className="joy-down"
              >
                ⌄
              </button>
              <button
                aria-label="Girar a la izquierda"
                onClick={() => act('Girar a la izquierda')}
                className="joy-left"
              >
                ‹
              </button>
              <button
                aria-label="Girar a la derecha"
                onClick={() => act('Girar a la derecha')}
                className="joy-right"
              >
                ›
              </button>
              <div className="joy-center">
                <Footprints size={22} />
              </div>
            </div>
            <div className="joy-hint">TOCA UNA DIRECCIÓN</div>
          </div>
          <div className="slider-line">
            <label htmlFor="speed">Velocidad</label>
            <input
              id="speed"
              type="range"
              min="10"
              max="100"
              value={speed}
              onChange={(e) => setSpeed(+e.target.value)}
            />
            <b>
              {speed}
              <small>%</small>
            </b>
          </div>
          <div className="play-controls">
            <button className="soft" onClick={() => act('Saludar')}>
              ✋ <span>Saludar</span>
            </button>
            <button className="soft" onClick={() => act('Bailar')}>
              ♫ <span>Bailar</span>
            </button>
            <button
              className="soft"
              onClick={() => act(expression === 'Dormido' ? 'Despertar' : 'Dormir')}
            >
              ☾ <span>{expression === 'Dormido' ? 'Despertar' : 'Dormir'}</span>
            </button>
          </div>
        </section>
        <section className="play-stage">
          <div className="stage-header">
            <span className="eyebrow">EN ESCENA</span>
            <span className="sim-pill">
              <span /> SIMULACIÓN
            </span>
          </div>
          <div className="play-mascot">
            <div className="stage-glow" />
            <VariantModelView
              variant={variant}
              expression={expression}
              jointTargetsDeg={jointTargets}
              walking={[
                'Caminar',
                'Retroceder',
                'Girar a la izquierda',
                'Girar a la derecha',
                'Bailar',
              ].includes(motion)}
              amplitudeDeg={amplitude}
              frequencyHz={frequency}
              gait={gait === 'trot' ? 'trot' : 'walk'}
              kneeCoupling={kneeCoupling}
              className="play-twin"
            />
          </div>
          <div className="stage-footer">
            <div>
              <small>MOVIMIENTO ACTUAL</small>
              <b>{motion}</b>
            </div>
            <button className="stop-button" onClick={() => act('STOP')}>
              <CircleStop size={16} /> STOP
            </button>
          </div>
        </section>
        <section className="head-card">
          <div className="card-title">
            <div>
              <span className="eyebrow">CURIOSIDAD</span>
              <h3>Mover la cabecita</h3>
            </div>
            <span className="head-emoji">◡</span>
          </div>
          {isOriginal ? (
            <>
              <div className="slider-line">
                <label htmlFor="head">Giro de cabeza</label>
                <input
                  id="head"
                  type="range"
                  min={getJointVisualLimitsDeg('head_yaw')[0]}
                  max={getJointVisualLimitsDeg('head_yaw')[1]}
                  value={head}
                  onChange={(e) => setJoint(4, +e.target.value)}
                />
                <b>{head}°</b>
              </div>
              <div className="range-captions">
                <span>← izquierda</span>
                <span>derecha →</span>
              </div>
            </>
          ) : (
            <p className="variant-note">
              El control angular se habilitará con el CAD y la calibración de Mini V3.
            </p>
          )}
        </section>
        <section className="arm-card">
          <div className="arm-icon">
            <ShieldCheck size={20} />
          </div>
          <div>
            <b>{armed ? 'EWOK armado' : 'Armado de seguridad'}</b>
            <p>
              {armed
                ? 'El armado solo está reflejado en esta simulación.'
                : 'Arma para habilitar controles simulados.'}
            </p>
          </div>
          <button
            className={`switch ${armed ? 'on' : ''}`}
            aria-label="Cambiar armado simulado"
            aria-checked={armed}
            role="switch"
            onClick={() => setArmed(!armed)}
          >
            <i />
          </button>
        </section>
      </div>
    </>
  );
  const personality = (
    <>
      {pageHeading(
        'SU FORMA DE DECIR HOLA',
        'Personalidad',
        'Cada expresión cuenta una pequeña historia.',
      )}
      <div className="personality-layout">
        <section className="face-stage">
          <div className="eyebrow">VISTA PREVIA OLED · 128 × 64</div>
          <div className="oled">
            <div className="oled-face" data-expression={expression}>
              <div
                className={`oled-eye ${expression === 'Dormido' || expression === 'Parpadeo' ? 'closed' : ''}`}
              />
              <div
                className={`oled-eye ${expression === 'Dormido' || expression === 'Parpadeo' ? 'closed' : ''}`}
              />
              <div className="oled-mouth" />
            </div>
            <span className="oled-label">EWOK · {expression.toUpperCase()}</span>
          </div>
          <div className="face-caption">
            <b>{expression}</b>
            <span>En pantalla · monocromática</span>
          </div>
        </section>
        <section className="expression-list">
          <div className="card-title">
            <div>
              <span className="eyebrow">ELIGE UNA EXPRESIÓN</span>
              <h3>¿Cómo se siente?</h3>
            </div>
          </div>
          <div className="face-grid">
            {faces.map((f, i) => (
              <button
                onClick={() => setExpression(f)}
                className={`face-option ${expression === f ? 'selected' : ''}`}
                key={f}
              >
                <span className={`face-preview face-${i}`}>
                  <i />
                  <i />
                  <em />
                </span>
                <b>{f}</b>
                {expression === f && <Check size={14} />}
              </button>
            ))}
          </div>
          <div className="expression-tip">
            <Sparkles size={16} />
            <span>
              {isOriginal
                ? 'La expresión vive en esta vista previa. El OLED físico de V2.2 no se declara conectado.'
                : 'La expresión Mini está en vista previa; controlador OLED, bus y pines aún no están definidos.'}
            </span>
          </div>
        </section>
      </div>
      <div className="personality-bottom">
        <div>
          <Sparkles size={19} />
          <div>
            <b>Pequeñas señales, mucho carácter</b>
            <p>La mirada de EWOK cambia con cada momento.</p>
          </div>
        </div>
        <button
          className="primary"
          onClick={() => setExpression(faces[(faces.indexOf(expression) + 1) % faces.length])}
        >
          Sorpréndeme <MoveUpRight size={15} />
        </button>
      </div>
    </>
  );
  function toggleVoice() {
    const speechWindow = window as Window & {
      SpeechRecognition?: new () => SpeechRecognitionLike;
      webkitSpeechRecognition?: new () => SpeechRecognitionLike;
    };
    const Speech = speechWindow.SpeechRecognition || speechWindow.webkitSpeechRecognition;
    if (voice) {
      recognitionRef.current?.stop();
      recognitionRef.current = null;
      setVoice(false);
      return;
    }
    if (!Speech) {
      notify('Este navegador no admite voz · usa las frases manuales');

      return;
    }
    const recognition = new Speech();
    recognitionRef.current = recognition;
    recognition.lang = 'es-MX';
    recognition.interimResults = false;
    recognition.maxAlternatives = 1;
    setVoice(true);
    recognition.onresult = (event) => {
      const said = event.results[0][0].transcript.toLowerCase();
      let command = '';
      if (said.includes('detén') || said.includes('detente') || said.includes('para'))
        command = 'STOP';
      else if (said.includes('camina') || said.includes('caminar')) command = 'Caminar';
      else if (said.includes('baila') || said.includes('bailar')) command = 'Bailar';
      else if (said.includes('saluda') || said.includes('salúdame')) command = 'Saludar';
      else if (said.includes('duerme')) command = 'Dormir';
      else if (said.includes('despierta')) command = 'Despertar';
      else if (said.includes('mira') && said.includes('izquierda'))
        command = 'Mirar a la izquierda';
      else if (said.includes('mira') && said.includes('derecha')) command = 'Mirar a la derecha';
      else if (said.includes('izquierda')) command = 'Girar a la izquierda';
      else if (said.includes('derecha')) command = 'Girar a la derecha';
      if (command) act(command);
      else notify(`No reconocí “${said}” · elige una frase manual`);
      setVoice(false);
    };
    recognition.onerror = () => {
      setVoice(false);
      notify('No se pudo usar el micrófono · elige una frase manual');
    };
    recognition.onend = () => {
      recognitionRef.current = null;
      setVoice(false);
    };
    recognition.start();
  }
  const voicePage = (
    <>
      {pageHeading(
        'HABLA A TU MANERA',
        'Una voz familiar',
        'Prueba comandos con el micrófono o elige una frase.',
      )}
      <div className="voice-layout">
        <section className="voice-card">
          <div className="voice-orb">
            <div className="voice-orb-inner">
              <AudioLines size={30} />
            </div>
            <span className="voice-ring r1" />
            <span className="voice-ring r2" />
          </div>
          <h3>{voice ? 'Te escucho…' : '¿Qué le decimos?'}</h3>
          <p>
            {voice
              ? 'Di una frase en español.'
              : 'El reconocimiento de voz usa el micrófono de este dispositivo.'}
          </p>
          <button
            className={`primary voice-button ${voice ? 'listening' : ''}`}
            onClick={toggleVoice}
          >
            <AudioLines size={17} />
            {voice ? 'Detener escucha' : 'Probar micrófono'}
          </button>
          <small className="browser-note">
            El audio se procesa en el navegador. Comandos solo en simulación.
          </small>
        </section>
        <section className="phrase-card">
          <div className="card-title">
            <div>
              <span className="eyebrow">FRASES QUE ENTIENDE</span>
              <h3>También puedes tocar</h3>
            </div>
            <span className="manual-pill">MODO MANUAL</span>
          </div>
          <div className="phrase-list">
            {[
              ['“EWOK, camina”', 'Caminar'],
              ['“EWOK, detente”', 'STOP'],
              ['“EWOK, baila”', 'Bailar'],
              ['“EWOK, salúdame”', 'Saludar'],
              ['“EWOK, duerme”', 'Dormir'],
              ['“EWOK, despierta”', 'Despertar'],
              ['“EWOK, mira a la izquierda”', 'Mirar a la izquierda'],
              ['“EWOK, mira a la derecha”', 'Mirar a la derecha'],
            ].map(([text, cmd]) => (
              <button key={text} onClick={() => act(cmd)}>
                <span>{text}</span>
                <MoveUpRight size={14} />
              </button>
            ))}
          </div>
        </section>
      </div>
    </>
  );
  const studio = (
    <>
      {pageHeading(
        'PARA MENTES CURIOSAS',
        'Studio',
        'Un espacio de pruebas para los movimientos de EWOK.',
      )}
      <div className="studio-banner">
        <div className="studio-icon">
          <Waves size={20} />
        </div>
        <div>
          <b>Banco de pruebas · solo simulación</b>
          <p>Los ángulos son referencias ordenadas. No son lecturas de posición medida.</p>
        </div>
        <span className="sim-pill">
          <span /> SIMULACIÓN
        </span>
      </div>
      {isOriginal ? (
        <>
          <div className="studio-grid">
            <section className="servo-card">
              <div className="card-title">
                <div>
                  <span className="eyebrow">ARTICULACIONES</span>
                  <h3>Nueve pivotes</h3>
                </div>
                <button
                  className="text-link"
                  onClick={() => {
                    setJointTargets([0, 0, 0, 0, 0, 0, 0, 0, 0]);
                    setHead(0);
                  }}
                >
                  Centrar <Zap size={14} />
                </button>
              </div>
              {[
                'Pata delantera izquierda',
                'Pata delantera derecha',
                'Pata trasera izquierda',
                'Pata trasera derecha',
                'Cabeza',
              ].map((name, i) => {
                const limits = getJointVisualLimitsDeg(EWOK_V2_CONTROL_ORDER[i]);
                return (
                  <div className="servo-row" key={name}>
                    <div>
                      <b>{name}</b>
                      <small>SG90 · consigna simulada</small>
                    </div>
                    <input
                      aria-label={name}
                      type="range"
                      min={limits[0]}
                      max={limits[1]}
                      value={jointTargets[i]}
                      onChange={(e) => setJoint(i, +e.target.value)}
                    />
                    <output>{jointTargets[i]}°</output>
                  </div>
                );
              })}
              {[
                'Rodilla delantera izquierda',
                'Rodilla delantera derecha',
                'Rodilla trasera izquierda',
                'Rodilla trasera derecha',
              ].map((name, knee) => {
                const absoluteLimits = [
                  kneeNeutralDeg + kneeDeltaLimitsDeg[0],
                  kneeNeutralDeg + kneeDeltaLimitsDeg[1],
                ];
                const estimatedAngleDeg = kneeNeutralDeg + jointTargets[knee + 5];
                return (
                  <div className="servo-row passive-joint-row" key={name}>
                    <div>
                      <b>{name}</b>
                      <small>Pasiva Â· estimación del modelo</small>
                    </div>
                    <input
                      aria-label={name}
                      type="range"
                      min={absoluteLimits[0]}
                      max={absoluteLimits[1]}
                      value={estimatedAngleDeg}
                      onChange={(e) => setJoint(knee + 5, +e.target.value - kneeNeutralDeg)}
                    />
                    <output>{estimatedAngleDeg}° estimados</output>
                  </div>
                );
              })}
            </section>
            <section className="params-card">
              <div className="card-title">
                <div>
                  <span className="eyebrow">MARCHA PARAMÉTRICA</span>
                  <h3>Un paso a la vez</h3>
                </div>
                <Footprints size={18} />
              </div>
              <label>
                Amplitud · {amplitude}°
                <input
                  aria-label="Amplitud de marcha"
                  type="range"
                  min="5"
                  max={maxHipVisualDeltaDeg}
                  value={amplitude}
                  onChange={(e) => setAmplitude(+e.target.value)}
                />
              </label>
              <label>
                Frecuencia · {frequency.toFixed(1)} Hz
                <input
                  aria-label="Frecuencia de marcha"
                  type="range"
                  min="0.2"
                  max="2"
                  step="0.1"
                  value={frequency}
                  onChange={(e) => setFrequency(+e.target.value)}
                />
              </label>
              <label>
                Desfase entre patas
                <select
                  aria-label="Patrón de marcha"
                  value={gait}
                  onChange={(e) => setGait(e.target.value)}
                >
                  <option value="trot">Trote diagonal</option>
                  <option value="walk">Caminata secuencial</option>
                </select>
              </label>
              <label>
                Acoplamiento estimado de rodilla · {kneeCoupling.toFixed(1)}×
                <input
                  aria-label="Acoplamiento estimado de rodilla pasiva"
                  type="range"
                  min="0"
                  max="1"
                  step="0.1"
                  value={kneeCoupling}
                  onChange={(e) => setKneeCoupling(+e.target.value)}
                />
              </label>
              <label>
                Filtro IIR · {cutoff.toFixed(1)} Hz
                <input
                  aria-label="Frecuencia de corte del filtro IIR"
                  type="range"
                  min="0.2"
                  max="12"
                  step="0.2"
                  value={cutoff}
                  onChange={(e) => setCutoff(+e.target.value)}
                />
              </label>
              <div className="studio-twin-wrap">
                <VariantModelView
                  variant={variant}
                  expression={expression}
                  jointTargetsDeg={jointTargets}
                  walking={armed && motion !== 'En reposo' && motion !== 'Detenido'}
                  amplitudeDeg={amplitude}
                  frequencyHz={frequency}
                  gait={gait === 'trot' ? 'trot' : 'walk'}
                  kneeCoupling={kneeCoupling}
                  className="studio-twin"
                />
              </div>
              <div className="wave">
                <div />
              </div>
              <small>
                {gait === 'trot' ? 'Desfase diagonal' : 'Desfase secuencial'} · idealizada, sin
                garantía de locomoción
              </small>
            </section>
          </div>
          <StudioCharts
            amplitude={amplitude}
            frequency={frequency}
            gait={gait === 'trot' ? 'trot' : 'walk'}
            cutoff={cutoff}
            centers={{
              frontLeft: jointTargets[0],
              frontRight: jointTargets[1],
              rearLeft: jointTargets[2],
              rearRight: jointTargets[3],
              head: jointTargets[4],
            }}
          />
          <ModelContractCard />
        </>
      ) : (
        <section className="mini-studio-card" data-testid="mini-studio-pending">
          <span className="model-contract-icon">
            <Waves size={18} />
          </span>
          <div>
            <span className="eyebrow">EWOK MINI · V3</span>
            <h3>Studio estará disponible con el CAD</h3>
            <p>
              El firmware compila el núcleo C compartido: filtros IIR, runtime quintico,
              trayectorias con límites y generador de expresiones OLED.
            </p>
            <small>
              Este panel no fija ángulos, geometría ni calibración. El runtime falla cerrado y las
              salidas físicas siguen bloqueadas.
            </small>
          </div>
          <span className="model-contract-state">En desarrollo</span>
        </section>
      )}
    </>
  );
  const diagnostics = (
    <>
      {pageHeading(
        'ESTADO DEL SISTEMA',
        'Diagnostics',
        'Información de esta sesión de simulación.',
      )}
      <div className="diagnostic-warning">
        <ShieldCheck size={19} />
        <div>
          <b>Vista de simulación</b>
          <span>Estos indicadores no son lecturas de un dispositivo físico.</span>
        </div>
        <span className="sim-pill">
          <span /> HARDWARE DESCONECTADO
        </span>
      </div>
      <div className="diagnostic-actions">
        <button
          className="soft"
          onClick={() => {
            const down = !simLinkDown;
            setSimLinkDown(down);
            if (!down) setSimReconnects((n) => n + 1);
            setLogs((previous) =>
              [
                `${new Date().toLocaleTimeString('es-MX')} · ${down ? 'Pérdida simulada' : 'Reconexión simulada'}`,
                ...previous,
              ].slice(0, 12),
            );
          }}
        >
          {simLinkDown ? 'Restablecer enlace simulado' : 'Simular pérdida de conexión'}
        </button>
        <button
          className="soft"
          onClick={() => {
            setSimCrcErrors((n) => n + 1);
            setLogs((previous) =>
              [`${new Date().toLocaleTimeString('es-MX')} · Error CRC simulado`, ...previous].slice(
                0,
                12,
              ),
            );
          }}
        >
          Inyectar error CRC
        </button>
      </div>
      <div className="diag-grid">
        {(isOriginal
          ? [
              ['FRDM-KL25Z · controlador', 'No conectado', 'cpu'],
              ['ESP32 · puente Wi-Fi', simLinkDown ? 'Pérdida simulada' : 'No conectado', 'wifi'],
              [
                'UART · enlace serial',
                simLinkDown ? 'Desconectado simulado' : 'Sin enlace',
                'radio',
              ],
            ]
          : [
              ['ESP32 · controlador único', 'Simulado · no conectado', 'cpu'],
              ['PWM · cinco SG90', 'Bloqueado · sin pines', 'radio'],
              ['I²C · OLED', 'Pendiente · sin controlador', 'wifi'],
            ]
        )
          .concat([
            ['Latencia', '— ms', 'gauge'],
            ['Acciones simuladas', String(logs.length), 'send'],
            ['Errores CRC', String(simCrcErrors), 'check'],
            ['Reconexiones', String(simReconnects), 'radio'],
          ])
          .map(([title, val, icon]) => (
            <div className="diag-tile" key={title}>
              <span className="diag-icon">
                {icon === 'cpu' ? (
                  <Cpu />
                ) : icon === 'wifi' ? (
                  <Wifi />
                ) : icon === 'radio' ? (
                  <Radio />
                ) : icon === 'gauge' ? (
                  <Gauge />
                ) : icon === 'send' ? (
                  <MoveUpRight />
                ) : (
                  <Check />
                )}
              </span>
              <small>{title}</small>
              <b>{val}</b>
              <span className="not-measured">No medido · simulación</span>
            </div>
          ))}
      </div>
      {isOriginal ? (
        <ElectricalDiagram />
      ) : (
        <section className="mini-studio-card" data-testid="mini-electrical-pending">
          <span className="model-contract-icon">
            <Zap size={18} />
          </span>
          <div>
            <span className="eyebrow">ALIMENTACIÓN Y CONEXIONES · MINI V3</span>
            <h3>Diagrama pendiente de la placa y el CAD</h3>
            <p>
              No se asignan GPIO, controlador/dirección OLED, corriente pico ni presupuesto de
              alimentación sin los componentes exactos y sus hojas de datos.
            </p>
            <small>
              USB-C es la entrada prevista; no valida por sí sola la alimentación de cinco SG90.
            </small>
          </div>
        </section>
      )}
      <section className="log-card">
        <div className="card-title">
          <div>
            <span className="eyebrow">ACTIVIDAD LOCAL</span>
            <h3>Registro de comandos</h3>
          </div>
          <span className="empty-state">Esta sesión · simulación</span>
        </div>
        {logs.length ? (
          <div className="activity-list">
            {logs.map((item, index) => (
              <div key={`${item}-${index}`}>
                <Command size={14} />
                <span>{item}</span>
                <small>SIMULADO</small>
              </div>
            ))}
          </div>
        ) : (
          <div className="log-empty">
            <div>
              <Command size={21} />
            </div>
            <b>Aún no hay comandos</b>
            <span>Los movimientos de prueba aparecerán aquí.</span>
          </div>
        )}
      </section>
    </>
  );
  const settings = (
    <>
      {pageHeading('A TU GUSTO', 'Settings', 'Un espacio cómodo para ti y seguro para EWOK.')}
      <div className="settings-list">
        <section className="settings-card variant-settings-card">
          <div className="settings-title">
            <span className="settings-icon">
              <Bot size={18} />
            </span>
            <div>
              <b>
                {activeProfile.name} {activeProfile.version}
              </b>
              <small>
                {activeProfile.role === 'principal' ? 'Variante principal' : 'Variante adicional'} ·{' '}
                {activeProfile.lifecycle === 'in-development'
                  ? 'en desarrollo'
                  : 'disponible en simulación'}
              </small>
            </div>
          </div>
          <span className="manual-pill">{activeProfile.controller}</span>
        </section>
        <section className="settings-card">
          <div className="settings-title">
            <span className="settings-icon">
              <Sun size={18} />
            </span>
            <div>
              <b>Apariencia</b>
              <small>Elige cómo se ve tu espacio</small>
            </div>
          </div>
          <div className="segmented">
            <button
              className={themeMode === 'light' ? 'picked' : ''}
              onClick={() => setThemeMode('light')}
            >
              <Sun size={15} /> Claro
            </button>
            <button
              className={themeMode === 'dark' ? 'picked' : ''}
              onClick={() => setThemeMode('dark')}
            >
              <Moon size={15} /> Oscuro
            </button>
            <button
              className={themeMode === 'auto' ? 'picked' : ''}
              onClick={() => setThemeMode('auto')}
            >
              <Sparkles size={15} /> Auto
            </button>
          </div>
        </section>
        <section className="settings-card">
          <div className="settings-title">
            <span className="settings-icon">
              <Wifi size={18} />
            </span>
            <div>
              <b>Conexión</b>
              <small>El hardware no está conectado</small>
            </div>
          </div>
          <span className="manual-pill">SIMULACIÓN ACTIVA</span>
        </section>
        <section className="settings-card">
          <div className="settings-title">
            <span className="settings-icon">
              <ShieldCheck size={18} />
            </span>
            <div>
              <b>Seguridad de movimiento</b>
              <small>Al reconectar, EWOK arranca desarmado.</small>
            </div>
          </div>
          <span className="safe-tag">
            <Check size={13} /> Activada
          </span>
        </section>
        <section className="settings-card">
          <div className="settings-title">
            <span className="settings-icon">
              <AudioLines size={18} />
            </span>
            <div>
              <b>Voz</b>
              <small>Micrófono de este dispositivo · sin micrófono físico</small>
            </div>
          </div>
          <button className="text-link" onClick={() => setPage('Voice')}>
            Configurar <MoveUpRight size={14} />
          </button>
        </section>
        <section className="settings-card calibration">
          <div className="settings-title">
            <span className="settings-icon">
              <Gauge size={18} />
            </span>
            <div>
              <b>Calibración</b>
              <small>Los límites deben configurarse con el mecanismo físico instalado.</small>
            </div>
          </div>
          <button className="soft" disabled>
            Disponible al integrar hardware
          </button>
        </section>
      </div>
    </>
  );
  const content: Record<Page, React.ReactNode> = {
    Home: home,
    Play: play,
    Personality: personality,
    Voice: voicePage,
    Studio: studio,
    Diagnostics: diagnostics,
    Settings: settings,
  };
  return (
    <div className="app-shell">
      {header}
      {sidebar}
      <main className="main-content">
        {content[page]}
        <footer>
          <span>
            EWOK <b>·</b> Embedded Walking & Organic Kinematics
          </span>
          <span>Small steps. Big personality.</span>
        </footer>
      </main>
      {notice && (
        <div role="status" className="toast">
          <Check size={16} />
          {notice}
        </div>
      )}
    </div>
  );
}

createRoot(document.getElementById('root')!).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>,
);
