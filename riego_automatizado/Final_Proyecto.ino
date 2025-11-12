#include <DHT.h>
#include <DHT_U.h>
#include <WiFi.h>
#include <WebServer.h>

const char* wifiSsid = "RedmiNote14";
const char* wifiPassword = "Juanse1234";
WebServer webServer(80);

// ---------------------- CONFIGURACION DE PINES ----------------------
#define PIN_DHT 5
#define PIN_LED_ROJO 13
#define PIN_LED_AMARILLO 12  // Pin del LED Amarillo
#define PIN_LED_VERDE 14
#define PIN_TRIG 27                      // HC-SR04 Trigger
#define PIN_ECHO 2                       // HC-SR04 Echo
#define PIN_HUMEDAD_SUELO_RESISTIVO 35   // Sensor Resistivo (YL-69/YL-38)
#define PIN_HUMEDAD_SUELO_CAPACITIVO 34  // Pin para Sensor Capacitivo (ej. V1.2)
#define PIN_RELAY 15


#define DHTTYPE DHT11
DHT dht(PIN_DHT, DHTTYPE);


const int UMBRAL_SEQUEDAD = 3000;


const float TEMP_MINIMA_OPTIMA = 10.0;
const float TEMP_MAXIMA_OPTIMA = 35.0;


const int DISTANCIA_MAXIMA_NORMAL = 7;


float g_temperatura = 0.0;
float g_humedad_ambiente = 0.0;
long g_distanciaCm = 0;
int g_lecturaHumedadResistivo = 0;


long leerDistanciaCm();
void handleRoot();
void handleData();

// Funcion para leer la distancia del sensor ultrasonico (mantenida igual)
long leerDistanciaCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long duracion = pulseIn(PIN_ECHO, HIGH);
  long distancia = duracion / 58;

  return distancia;
}


// Ruta simple para verificar que el servidor está activo
void handleRoot() {
  String html = "<html><body><h1>Servidor de Monitoreo Activo</h1>";
  html += "<p>Datos de sensores disponibles en: <a href='/data'>/data</a></p></body></html>";
  webServer.send(200, "text/html", html);
}

// Ruta que envía UNICAMENTE los datos de los sensores solicitados en JSON
void handleData() {

    webServer.sendHeader("Access-Control-Allow-Origin", "*");
    webServer.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    webServer.sendHeader("Access-Control-Allow-Headers", "Content-Type");

    String json = "{";
    json += "\"temperatura\":" + String(g_temperatura, 1) + ",";
    json += "\"humedadAmbiental\":" + String(g_humedad_ambiente, 0) + ",";
    json += "\"humedadSueloADC\":" + String(g_lecturaHumedadResistivo) + ",";
    json += "\"distanciaCm\":" + String(g_distanciaCm);
    json += "}";

    webServer.send(200, "application/json", json);
  }


  // ---------------------- SETUP ----------------------
  void setup() {

    Serial.begin(115200);
    Serial.println("Inicio del sistema de riego con multiples sensores.");

    // ---------------------- CONEXION WIFI ----------------------
    WiFi.begin(wifiSsid, wifiPassword);
    Serial.print("Conectando a WiFi");

    // Timeout de 15 segundos para la conexión
    long startTime = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - startTime < 30000) {
      delay(500);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("\nWiFi conectado. ✔");
      Serial.print("Dirección IP: ");
      Serial.println(WiFi.localIP());

      // Configuracion de rutas del servidor
      webServer.on("/", HTTP_GET, handleRoot);
      webServer.on("/data", HTTP_GET, handleData);  // Ruta para los datos JSON
      webServer.begin();
      Serial.println("Servidor HTTP iniciado. 🌐");
    } else {
      Serial.println("\n¡ERROR! No se pudo conectar a la red WiFi.");
      // Si falla, sigue la ejecucion pero sin servidor web
    }


    // Inicializacion del sensor DHT
    dht.begin();
    Serial.println("Sensor DHT inicializado en pin D5.");

    // Configuracion de pines
    pinMode(PIN_LED_ROJO, OUTPUT);
    pinMode(PIN_LED_AMARILLO, OUTPUT);
    pinMode(PIN_LED_VERDE, OUTPUT);
    pinMode(PIN_RELAY, OUTPUT);
    pinMode(PIN_TRIG, OUTPUT);  // TRIG como SALIDA
    pinMode(PIN_HUMEDAD_SUELO_RESISTIVO, INPUT);
    pinMode(PIN_HUMEDAD_SUELO_CAPACITIVO, INPUT);
    pinMode(PIN_ECHO, INPUT);  // ECHO como ENTRADA

    // Estado inicial
    digitalWrite(PIN_RELAY, LOW);
    digitalWrite(PIN_LED_ROJO, LOW);
    digitalWrite(PIN_LED_AMARILLO, LOW);
    digitalWrite(PIN_LED_VERDE, HIGH);
    digitalWrite(PIN_TRIG, LOW);
  }


  // ---------------------- LOOP ----------------------
  void loop() {
    // CRÍTICO: Manejar peticiones web (DEBE ESTAR SIEMPRE AQUÍ)
    if (WiFi.status() == WL_CONNECTED) {
      webServer.handleClient();
    }

    // Bandera general para controlar el LED Amarillo (inicia apagado)
    bool alerta_amarilla = false;

    // --- 1. LECTURA DE SENSORES DE AMBIENTE (DHT11) ---
    float humedad_ambiente = dht.readHumidity();
    float temperatura = dht.readTemperature();

    if (isnan(humedad_ambiente) || isnan(temperatura)) {
      Serial.println("\n[DHT] ¡Error al leer del sensor DHT!");
      alerta_amarilla = true;

    } else {
      // *ACTUALIZA LAS VARIABLES GLOBALES PARA EL SERVIDOR*
      g_humedad_ambiente = humedad_ambiente;
      g_temperatura = temperatura;

      // Imprimir los valores de DHT
      Serial.println("\n--- DATOS DE AMBIENTE (DHT11) ---");
      Serial.print("Humedad ambiental: ");
      Serial.print(humedad_ambiente);
      Serial.println(" %");
      Serial.print("Temperatura: ");
      Serial.print(temperatura);
      Serial.println(" *C");

      // --- LOGICA DE ALERTA POR TEMPERATURA ---
      if (temperatura < TEMP_MINIMA_OPTIMA || temperatura > TEMP_MAXIMA_OPTIMA) {
        alerta_amarilla = true;
        Serial.println(">>> ¡ALERTA DE TEMPERATURA! Fuera del rango de 10 a 35 *C.");
      }
    }

    // --- 2. LECTURA DEL ULTRASONIDO (HC-SR04) ---
    long distanciaCm = leerDistanciaCm();
    // *ACTUALIZA LA VARIABLE GLOBAL PARA EL SERVIDOR*
    g_distanciaCm = distanciaCm;

    Serial.println("\n--- DATOS DE ULTRASONIDO (HC-SR04) ---");
    Serial.print("Distancia: ");
    Serial.print(distanciaCm);
    Serial.println(" cm");

    // --- LOGICA DE ALERTA POR ULTRASONIDO ---
    if (distanciaCm > DISTANCIA_MAXIMA_NORMAL) {
      alerta_amarilla = true;
      Serial.println(">>> ¡ALERTA DE DISTANCIA! Objeto detectado a mas de 7 cm.");
    }

    // --- CONTROL DEL LED AMARILLO ---
    if (alerta_amarilla) {
      digitalWrite(PIN_LED_AMARILLO, HIGH);
    } else {
      digitalWrite(PIN_LED_AMARILLO, LOW);
    }

    // --- 3. LECTURA DE HUMEDAD DEL SUELO ---

    // A) Sensor Resistivo (YL-69/YL-38)
    int lecturaHumedadResistivo = analogRead(PIN_HUMEDAD_SUELO_RESISTIVO);
    // *ACTUALIZA LA VARIABLE GLOBAL PARA EL SERVIDOR*
    g_lecturaHumedadResistivo = lecturaHumedadResistivo;

    // B) Sensor Capacitivo (V1.2, usa otra variable y pin)
    int lecturaHumedadCapacitivo = analogRead(PIN_HUMEDAD_SUELO_CAPACITIVO);

    Serial.println("\n--- DATOS DE HUMEDAD DEL SUELO ---");
    Serial.print("1. Resistivo (YL-69) Lectura: ");
    Serial.println(lecturaHumedadResistivo);
    Serial.print("2. Capacitivo (V1.2) Lectura: ");
    Serial.println(lecturaHumedadCapacitivo);

    // --- 4. LOGICA CONDICIONAL DE RIEGO (Usando el sensor Resistivo como referencia principal) ---

    if (lecturaHumedadResistivo >= UMBRAL_SEQUEDAD) {
      // SUELO SECO (Lectura ALTA).
      Serial.println(">>> ¡SUELO SECO! ACTIVANDO RIEGO...");

      digitalWrite(PIN_LED_ROJO, HIGH);  // Rojo (Seco/Riego ON)
      digitalWrite(PIN_LED_VERDE, LOW);
      digitalWrite(PIN_RELAY, HIGH);  // ACTIVA Rele (Riego ON)

    } else {
      // SUELO HUMEDO (Lectura BAJA).
      Serial.println(">>> Humedad adecuada. Riego APAGADO.");

      digitalWrite(PIN_LED_ROJO, LOW);
      digitalWrite(PIN_LED_VERDE, HIGH);  // Verde (Humeda/Riego OFF)
      digitalWrite(PIN_RELAY, LOW);       // DESACTIVA Rele (Riego OFF)
    }

    Serial.println("------------------------------------");

    // Pausa de 1 segundo entre lecturas
    delay(1000);
  }