// ioBroker JavaScript-Adapter: schickt die zusaetzlichen Werte fuer das 7,5"-Display
// als MQTT-Topics (retained) an den Broker. Einmal als neues Skript anlegen und starten.
//
// Links: Topic, das der Sketch abonniert. Rechts: DEIN ioBroker-Datenpunkt als Quelle.
// Nur die Quell-IDs rechts anpassen (Objekte-Tab -> ID kopieren). Leere Quelle = wird uebersprungen.
const MQTT_INSTANZ = 'mqtt.1';     // MQTT-Client-Instanz, verbunden mit 192.168.2.9:1883

// Audi/Reichweite wird bereits vom Skript "Audistatus - MQTT" gesendet -> hier nicht noetig
const ZUORDNUNG = {
  'temperatur/Aussen_min': '0_userdata.0.epaper.aussen_min_heute',   // gemessen, siehe unten
  'temperatur/Aussen_max': '0_userdata.0.epaper.aussen_max_heute',
  'heizung/Vorlauf':       'shelly.0.SHSW-1#E09988#1.ext.temperatureC1',
  'Audi/Geladen':          'go-e.0.loaded_energy_kwh',
  'Audi/Status':           'loxone.0.1d215b49-028a-8352-ffffc65c97652e26.textAndIcon',   // Klartext
  'wetter/Regen_1h':       '0_userdata.0.Regen_letzte_Stunde',
  'wetter/Regen_heute':    '0_userdata.0.Regen_heute',
  'wetter/Regen_gestern':  '0_userdata.0.Regen_gestern',
};

// ---------- Gemessenes Tages-Min/Max aus dem Aussenfuehler ----------
const FUEHLER_AUSSEN = 'shelly.1.ble.38:39:8f:86:f9:1b.temperature';
const ID_MIN = '0_userdata.0.epaper.aussen_min_heute';
const ID_MAX = '0_userdata.0.epaper.aussen_max_heute';
createState(ID_MIN, null, { name: 'Aussentemperatur Minimum heute', type: 'number', unit: '°C', role: 'value.temperature.min' });
createState(ID_MAX, null, { name: 'Aussentemperatur Maximum heute', type: 'number', unit: '°C', role: 'value.temperature.max' });

function minMaxPruefen(t) {
  if (typeof t !== 'number' || isNaN(t)) return;
  const mn = getState(ID_MIN).val, mx = getState(ID_MAX).val;
  if (mn === null || mn === undefined || t < mn) setState(ID_MIN, t, true);
  if (mx === null || mx === undefined || t > mx) setState(ID_MAX, t, true);
}
on({ id: FUEHLER_AUSSEN, change: 'ne' }, (obj) => minMaxPruefen(obj.state.val));
// Um Mitternacht mit dem aktuellen Wert neu beginnen
schedule('0 0 * * *', () => {
  const t = getState(FUEHLER_AUSSEN).val;
  setState(ID_MIN, t, true); setState(ID_MAX, t, true);
});
// Beim Start: falls noch leer, mit aktuellem Wert fuellen
setTimeout(() => minMaxPruefen(getState(FUEHLER_AUSSEN).val), 1000);

function senden(topic, wert) {
  if (wert === null || wert === undefined) return;
  sendTo(MQTT_INSTANZ, 'sendMessage2Client', { topic: topic, message: String(wert), retain: true });
}

setTimeout(() => {
for (const [topic, quelle] of Object.entries(ZUORDNUNG)) {
  if (!quelle) continue;
  if (!existsState(quelle)) { log(`Quelle fehlt: ${quelle} (fuer ${topic})`, 'warn'); continue; }
  senden(topic, getState(quelle).val);                        // beim Start einmal senden
  on({ id: quelle, change: 'ne' }, (obj) => senden(topic, obj.state.val));   // danach bei jeder Aenderung
}
}, 2000);   // nach dem Anlegen der Min/Max-Datenpunkte
