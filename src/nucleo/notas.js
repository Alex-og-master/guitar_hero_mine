// Nombres de notas en español y utilidades de frecuencia.
export const NOMBRES = ['Do', 'Do♯', 'Re', 'Re♯', 'Mi', 'Fa', 'Fa♯', 'Sol', 'Sol♯', 'La', 'La♯', 'Si'];

// Cuerdas al aire en afinación estándar (de la 6.ª a la 1.ª), en número MIDI.
export const CUERDAS = [
  { nombre: '6.ª Mi', midi: 40 },
  { nombre: '5.ª La', midi: 45 },
  { nombre: '4.ª Re', midi: 50 },
  { nombre: '3.ª Sol', midi: 55 },
  { nombre: '2.ª Si', midi: 59 },
  { nombre: '1.ª Mi', midi: 64 },
];

export const midiAFrecuencia = (midi, la = 440) => la * Math.pow(2, (midi - 69) / 12);

export function frecuenciaANota(f, la = 440) {
  const midiExacto = 69 + 12 * Math.log2(f / la);
  const midi = Math.round(midiExacto);
  return {
    midi,
    nombre: NOMBRES[((midi % 12) + 12) % 12],
    octava: Math.floor(midi / 12) - 1,
    cents: Math.round((midiExacto - midi) * 100),
  };
}

export function cuerdaMasCercana(midi) {
  return CUERDAS.reduce((mejor, c) =>
    Math.abs(c.midi - midi) < Math.abs(mejor.midi - midi) ? c : mejor);
}
