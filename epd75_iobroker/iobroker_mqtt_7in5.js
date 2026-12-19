// ioBroker JavaScript-Adapter: schickt die zusaetzlichen Werte fuer das 7,5"-Display
// als MQTT-Topics (retained) an den Broker. Einmal als neues Skript anlegen und starten.
//
// Links: Topic, das der Sketch abonniert. Rechts: DEIN ioBroker-Datenpunkt als Quelle.
// Nur die Quell-IDs rechts anpassen (Objekte-Tab -> ID kopieren). Leere Quelle = wird uebersprungen.
const MQTT_INSTANZ = 'mqtt.1';     // MQTT-Client-Instanz, verbunden mit 192.168.2.9:1883

// Audi/Reichweite wird bereits vom Skript "Audistatus - MQTT" gesendet -> hier nicht noetig
const ZUORDNUNG = {
  'temperatur/Aussen_min': '0_userdata.0.geosphere.vorhersage.temp_min_24h',   // GeoSphere-Vorhersage naechste 24 h
  'temperatur/Aussen_max': '0_userdata.0.geosphere.vorhersage.temp_max_24h',
  'heizung/Vorlauf':       'shelly.0.SHSW-1#E09988#1.ext.temperatureC1',
  'Audi/Geladen':          'go-e.0.loaded_energy_kwh',
  'Audi/Status':           'loxone.0.1d215b49-028a-8352-ffffc65c97652e26.textAndIcon',   // Klartext
  'wetter/Regen_1h':       '0_userdata.0.Regen_letzte_Stunde',
  'wetter/Regen_heute':    '0_userdata.0.Regen_heute',
  'wetter/Regen_gestern':  '0_userdata.0.Regen_gestern',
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
