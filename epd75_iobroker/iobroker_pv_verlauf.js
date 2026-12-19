// ioBroker JavaScript-Adapter: fuellt den Datenpunkt fuer das Balkendiagramm
// "PV-Ertrag letzte 7 Tage" (6 Vortage + heute live aus pv.gesamt_heute).
// Datenpunkt-IDs an deine eigenen anpassen.
const ID_HEUTE   = 'javascript.0.energie.pv.gesamt_heute';   // kWh heute (PV1+PV2)
const ID_VERLAUF = 'javascript.0.energie.pv.verlauf_6tage';  // wird hier angelegt

createState(ID_VERLAUF, '[]', { name: 'PV-Ertrag letzte 6 Tage (kWh)', type: 'string', role: 'json' });

// Kurz vor Mitternacht den Tageswert anhaengen, nur die letzten 6 behalten
schedule('58 23 * * *', () => {
  let arr = [];
  try { arr = JSON.parse(getState(ID_VERLAUF).val || '[]'); } catch (e) { arr = []; }
  const heute = Number(getState(ID_HEUTE).val) || 0;
  arr.push(Math.round(heute * 10) / 10);
  setState(ID_VERLAUF, JSON.stringify(arr.slice(-6)), true);
});
