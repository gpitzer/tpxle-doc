// ioBroker JavaScript-Adapter: schickt die zusaetzlichen Werte fuer das 7,5"-Display
// als MQTT-Topics (retained) an den Broker. Einmal als neues Skript anlegen und starten.
//
// Links: Topic, das der Sketch abonniert. Rechts: DEIN ioBroker-Datenpunkt als Quelle.
// Nur die Quell-IDs rechts anpassen (Objekte-Tab -> ID kopieren). Leere Quelle = wird uebersprungen.
const MQTT_INSTANZ = 'mqtt.0';     // deine MQTT-Instanz (Broker oder Client)

const ZUORDNUNG = {
  'temperatur/Aussen_min': '',      // z.B. 'daswetter.0.NextDays.Location_1.Day_1.Minimale_Temperatur_value'
  'temperatur/Aussen_max': '',      // z.B. 'daswetter.0.NextDays.Location_1.Day_1.Maximale_Temperatur_value'
  'heizung/Vorlauf':       '',      // Vorlauftemperatur in °C
  'Audi/Reichweite':       '',      // z.B. 'vw-connect.0.<FIN>.status...rangeKm'
  'Audi/Geladen':          '',      // z.B. 'go-e.0.energy.loadedEnergyKWh' (kWh der aktuellen Ladung)
  'Audi/Status':           '',      // Text, z.B. 'go-e.0.status' oder eigener Text-Datenpunkt
  'wetter/Regen_1h':       '',      // mm
  'wetter/Regen_heute':    '',      // mm
  'wetter/Regen_gestern':  '',      // mm
};

function senden(topic, wert) {
  if (wert === null || wert === undefined) return;
  sendTo(MQTT_INSTANZ, 'sendMessage2Client', { topic: topic, message: String(wert), retain: true });
}

for (const [topic, quelle] of Object.entries(ZUORDNUNG)) {
  if (!quelle) continue;
  if (!existsState(quelle)) { log(`Quelle fehlt: ${quelle} (fuer ${topic})`, 'warn'); continue; }
  senden(topic, getState(quelle).val);                        // beim Start einmal senden
  on({ id: quelle, change: 'ne' }, (obj) => senden(topic, obj.state.val));   // danach bei jeder Aenderung
}
