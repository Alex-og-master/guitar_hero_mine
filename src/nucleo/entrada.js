// Abre la interfaz de audio y entrega la señal de un solo canal (la guitarra).
// La Scarlett Solo 4.ª gen manda la entrada 1 (jack del frontal: guitarra) por el canal izquierdo
// y la entrada 2 (XLR de atrás: micro) por el derecho.

export async function listarEntradas() {
  const dispositivos = await navigator.mediaDevices.enumerateDevices();
  return dispositivos.filter((d) => d.kind === 'audioinput');
}

export async function pedirPermiso() {
  // Hace falta un primer permiso para que el navegador enseñe los nombres de los dispositivos.
  const s = await navigator.mediaDevices.getUserMedia({ audio: true });
  s.getTracks().forEach((t) => t.stop());
}

export function crearContexto() {
  // Sin forzar la frecuencia: Firefox falla si el contexto y la entrada no van a la misma.
  return new AudioContext({ latencyHint: 'interactive' });
}

/**
 * @param {AudioContext} ctx
 * @param {{ deviceId?: string, canal?: 'izquierdo'|'derecho'|'mezcla' }} opciones
 * @returns {Promise<{ salida: AudioNode, stream: MediaStream, canales: number, cerrar: () => void }>}
 */
export async function abrirEntrada(ctx, { deviceId, canal = 'izquierdo' } = {}) {
  const stream = await navigator.mediaDevices.getUserMedia({
    audio: {
      deviceId: deviceId ? { exact: deviceId } : undefined,
      channelCount: { ideal: 2 },
      echoCancellation: false,
      noiseSuppression: false,
      autoGainControl: false,
      latency: { ideal: 0 },
      sampleRate: { ideal: 48000 },
    },
  });

  const fuente = ctx.createMediaStreamSource(stream);
  const canales = stream.getAudioTracks()[0]?.getSettings().channelCount ?? 2;

  // Siempre sacamos mono: un solo canal, que luego se reparte a los dos oídos.
  const mono = ctx.createGain();
  mono.channelCount = 1;
  mono.channelCountMode = 'explicit';
  mono.channelInterpretation = 'speakers';

  if (canal === 'mezcla' || canales < 2) {
    fuente.connect(mono);
  } else {
    const divisor = ctx.createChannelSplitter(2);
    fuente.connect(divisor);
    divisor.connect(mono, canal === 'izquierdo' ? 0 : 1);
  }

  return {
    salida: mono,
    stream,
    canales,
    cerrar() {
      fuente.disconnect();
      mono.disconnect();
      stream.getTracks().forEach((t) => t.stop());
    },
  };
}

/** Latencia estimada en milisegundos (entrada + proceso + salida), según lo que informa el navegador. */
export function latenciaEstimada(ctx, stream) {
  const ajustes = stream?.getAudioTracks()[0]?.getSettings() ?? {};
  const entrada = (ajustes.latency ?? 0) * 1000;
  const base = (ctx.baseLatency ?? 0) * 1000;
  const salida = (ctx.outputLatency ?? 0) * 1000;
  return { entrada, base, salida, total: entrada + base + salida };
}
