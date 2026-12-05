
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

#define DHT_PIN 4
#define DHT_TYPE DHT22

#define LED_VERTE 5
#define LED_ROUGE 2
#define BUTTON_PIN 18


const float TEMP_MIN = 20.0;
const float TEMP_MAX = 30.0;
const float TEMP_TEST = 35.0;


const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";


const char* MQTT_BROKER = "broker.hivemq.com";
const int MQTT_PORT = 1883;

const char* MQTT_TOPIC =
  "iotmonitor/AKKA-ABDELHAK/temperature";

const char* DEVICE_ID = "esp32-labo-01";


DHT dht(DHT_PIN, DHT_TYPE);

WiFiClient espClient;
PubSubClient mqtt(espClient);







bool modeTest = false;

bool dernierEtatLu = HIGH;
bool etatBoutonStable = HIGH;

unsigned long dernierChangement = 0;
unsigned long derniereMesure = 0;
unsigned long derniereTentativeMQTT = 0;

const unsigned long INTERVALLE = 2000;
const unsigned long ANTI_REBOND = 50;







void connecterWiFi() {

  Serial.print("Connexion Wi-Fi");

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("Wi-Fi connecté");

  Serial.print("Adresse IP : ");
  Serial.println(WiFi.localIP());
}







void connecterMQTT() {

  if (mqtt.connected()) {
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  Serial.println("Connexion MQTT...");

  String clientId = "esp32-" +
    String(random(0, 99999999));

  if (mqtt.connect(clientId.c_str())) {

    Serial.println("MQTT connecté");

  } else {

    Serial.print("Erreur MQTT : ");
    Serial.println(mqtt.state());
  }
}







void gererBouton() {

  bool etatActuel = digitalRead(BUTTON_PIN);

  if (etatActuel != dernierEtatLu) {

    dernierChangement = millis();
    dernierEtatLu = etatActuel;
  }

  if (millis() - dernierChangement >= ANTI_REBOND) {

    if (etatActuel != etatBoutonStable) {

      etatBoutonStable = etatActuel;

      if (etatBoutonStable == LOW) {

        modeTest = !modeTest;

        if (modeTest) {

          Serial.println("Mode TEST ALERTE activé");

        } else {

          Serial.println("Mode NORMAL activé");
        }
      }
    }
  }
}





bool verifierSeuil(float temperature) {

  bool alerte = temperature > TEMP_MAX;

  if (alerte) {

    digitalWrite(LED_VERTE, LOW);
    digitalWrite(LED_ROUGE, HIGH);

    Serial.println(
      "ALERTE : température supérieure à 30 °C"
    );

  } else if (temperature >= TEMP_MIN) {

    digitalWrite(LED_VERTE, HIGH);
    digitalWrite(LED_ROUGE, LOW);

    Serial.println("Température normale");

  } else {

    digitalWrite(LED_VERTE, LOW);
    digitalWrite(LED_ROUGE, LOW);

    Serial.println(
      "Température inférieure à 20 °C"
    );
  }
Serial.print("LED verte : ");
Serial.println(digitalRead(LED_VERTE) == HIGH ? "Allumée" : "Éteinte");

Serial.print("LED rouge : ");
Serial.println(digitalRead(LED_ROUGE) == HIGH ? "Allumée" : "Éteinte");
  return alerte;
}







void publierTemperature(float temperature,
                         bool alerte) {

  String message = "{";

  message += "\"deviceId\":\"";
  message += DEVICE_ID;
  message += "\",";

  message += "\"temperature\":";
  message += String(temperature, 1);
  message += ",";

  message += "\"unit\":\"C\",";

  message += "\"alert\":";
  message += (alerte ? "true" : "false");

  message += "}";

  if (mqtt.connected() &&
      mqtt.publish(MQTT_TOPIC, message.c_str())) {

    Serial.print("Publié sur : ");
    Serial.println(MQTT_TOPIC);

    Serial.print("Message : ");
    Serial.println(message);

  } else {

    Serial.println("Échec de publication MQTT");
  }
}




void lireCapteur() {

  float temperatureCapteur = dht.readTemperature();
  float humidite = dht.readHumidity();

  if (isnan(temperatureCapteur) ||
      isnan(humidite)) {

    Serial.println("Erreur de lecture du DHT22");

    digitalWrite(LED_VERTE, LOW);
    digitalWrite(LED_ROUGE, LOW);

    return;
  }

  float temperature = temperatureCapteur;

  if (modeTest) {
    temperature = TEMP_TEST;
  }


  Serial.print("Mode : ");
  Serial.println(modeTest ? "TEST ALERTE" : "NORMAL");

  Serial.print("Température du capteur : ");
  Serial.print(temperatureCapteur, 1);
  Serial.println(" °C");

  Serial.print("Température utilisée : ");
  Serial.print(temperature, 1);
  Serial.println(" °C");

  Serial.print("Humidité : ");
  Serial.print(humidite, 1);
  Serial.println(" %");

  bool alerte = verifierSeuil(temperature);

  publierTemperature(temperature, alerte);
}






void setup() {

  Serial.begin(115200);

  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  digitalWrite(LED_VERTE, LOW);
  digitalWrite(LED_ROUGE, LOW);

  dht.begin();

  Serial.println("Station IoT prête");

  connecterWiFi();

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);

  connecterMQTT();
}





void loop() {

  gererBouton();

  if (WiFi.status() != WL_CONNECTED) {
    WiFi.reconnect();
  }

  if (!mqtt.connected()) {

    if (millis() - derniereTentativeMQTT >= 5000) {

      derniereTentativeMQTT = millis();
      connecterMQTT();
    }
  }

  mqtt.loop();

  if (millis() - derniereMesure >= INTERVALLE) {

    derniereMesure = millis();

    lireCapteur();
  }

  delay(10);
}
