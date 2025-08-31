// Librerías necesarias para el proyecto ESP32.
// arduino_secrets.h: Se espera que contenga credenciales de WiFi (SSID y Contraseña), aunque no se usa directamente en este snippet.
#include "secrets.h" 
// ESPmDNS.h: Para configurar el servicio mDNS (Multicast DNS), permitiendo acceder al ESP32 por un nombre de host (e.g., "esp32.local").
#include <ESPmDNS.h>
// WiFiManager.h: Biblioteca para gestionar automáticamente la conexión WiFi. Si no puede conectar, crea un punto de acceso para configuración.
#include <WiFiManager.h>
// strings_en.h, wm_consts_en.h, wm_strings_en.h, wm_strings_es.h: Archivos de strings y constantes para WiFiManager, incluyendo soporte en español.
#include <strings_en.h>
#include <wm_consts_en.h>
#include <wm_strings_en.h>
#include <wm_strings_es.h>
// max6675.h: Librería para interactuar con el sensor de temperatura MAX6675 (termopar tipo K).
#include <max6675.h>
// WiFi.h: Biblioteca estándar de ESP32 para manejar la conectividad WiFi.
#include <WiFi.h>

// WebSocketsServer.h: Para crear un servidor WebSocket para comunicación bidireccional en tiempo real.
#include <WebSocketsServer.h>
// ArduinoJson.h: Para serializar y deserializar datos en formato JSON, útil para WebSockets.
#include <ArduinoJson.h>


// Pines de conexión para el termopar MAX6675.
int DO = 19;  // Data Out (SO) del MAX6675
int CS = 23;  // Chip Select (CS) del MAX6675
int CLK = 5;  // Clock (SCK) del MAX6675

// Pin para el LED de estado.
#define LED 2

// Estados para el parpadeo del LED, indicando diferentes fases del programa.
// Estos valores representan el tiempo de encendido/apagado del LED en milisegundos.
int state_1 = 50;    // Muy rápido: Inicio o buscando WiFi
int state_2 = 75;    // Rápido: Intentando conectar a WiFi
int state_3 = 100;   // Normal: WiFi conectado, inicializando servicios
int state_4 = 120;   // Un poco más lento: Operación normal
int state_5 = 150;   // Más lento: Otros estados
int state_6 = 500;   // Lento: Operación estable
int state_error = 1000; // Muy lento: Error de conexión o configuración
int cur_state = state_1; // Estado actual del parpadeo del LED, inicializado.

// Instancia del objeto MAX6675 para leer el termopar.
MAX6675 thermocouple(CLK, CS, DO);

// --- Configuración de Wi-Fi ---
// SSID y contraseña de la red WiFi a la que el ESP32 intentará conectarse.
// Nota: WiFiManager puede sobrescribir esto si se usa para configuración.
const char* ssid = "Brache";
const char* password = "23034087";

// --- Constantes del Termistor ---
// Aunque se incluyen constantes para un termistor NTC, el código actual utiliza el MAX6675.
// Estas variables pueden ser remanentes de una implementación anterior o para uso futuro.
const int thermistorPin = 35;          // Pin conectado al termistor (actualmente no utilizado con MAX6675)
const float referenceVoltage = 3.3;    // Voltaje de referencia de ADC del ESP32
const float referenceResistor = 10000; // Resistencia de la red divisora del termistor
const float beta = 3950;               // Valor Beta del termistor (para cálculo de temperatura)
const float nominalTemperature = 25;   // Temperatura nominal (en Celsius)
const float nominalResistance = 50000; // Resistencia a la temperatura nominal

// --- Variable Global para la Temperatura ---
// Almacena la última lectura de temperatura en grados Celsius.
float currentTemperatureC = 0.0;

// --- Servidor WebSockets ---
// Instancia del servidor WebSockets, escuchando en el puerto 81.
WebSocketsServer webSocketsServer = WebSocketsServer(81);


// --- Handles de Tareas de FreeRTOS ---
// Punteros para las tareas de FreeRTOS. Permiten controlar y gestionar las tareas.
TaskHandle_t tempReadTaskHandle = NULL;    // Para la tarea de lectura de temperatura
TaskHandle_t websocketSendTaskHandle = NULL; // Para la tarea de envío de datos por WebSocket
TaskHandle_t ledStateTaskHandle = NULL;    // Para la tarea de control del LED de estado
TaskHandle_t temp_in_serial_handle = NULL;    // Para la tarea de control del LED de estado
TaskHandle_t read_serial_handle = NULL;    // Para la tarea de control del LED de estado


//wifimanager 
WiFiManager wm;


/**
 * @brief Función para conectar el ESP32 a una red WiFi predefinida.
 *
 * Intenta conectar a la red WiFi usando el SSID y la contraseña definidos globalmente.
 * Muestra el progreso con puntos en el monitor serie y actualiza el estado del LED.
 * Una vez conectado, imprime la IP local.
 */
void connectToWiFi() {
  cur_state = state_1; // Actualiza el estado del LED a "buscando WiFi".
  Serial.print("Conectando a WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password); // Inicia la conexión WiFi.
  while (WiFi.status() != WL_CONNECTED) { // Espera hasta que el ESP32 se conecte.
    delay(500); // Pequeña pausa para evitar bloqueo.
    Serial.print("."); // Muestra progreso en el monitor serie.
    cur_state = state_2; // Actualiza el estado del LED a "intentando conectar".
  }
  Serial.println("\nWiFi Conectado!"); // Mensaje de éxito.
  Serial.print("Dirección IP: ");
  Serial.println(WiFi.localIP()); // Muestra la IP local obtenida.
  cur_state = state_3; // Actualiza el estado del LED a "WiFi conectado".
}

void connectToWifi_(){
   // Intenta auto-conectar. Si no puede, crea un punto de acceso con el nombre "Tostaineitor 3000".
 bool res;
  res = wm.autoConnect("Tostaineitor 3000");

  if (!res) {
    Serial.println("Failed to connect"); // Fallo en la conexión.
    // ESP.restart(); // Descomentar para reiniciar el ESP32 en caso de fallo.
    cur_state = state_error; // Actualiza el estado del LED a "error".
  } else {
    // Si llega aquí, significa que se conectó correctamente a una red WiFi.
    Serial.println("connected.");
    cur_state = state_6; // Actualiza el estado del LED a "conectado".
  }
}
/**
 * @brief Función para conectar el ESP32 a WiFi usando WiFiManager.
 *
 * WiFiManager es una herramienta útil para configurar las credenciales WiFi de forma sencilla.
 * Si el ESP32 no puede conectar a una red conocida, creará un punto de acceso
 * con el nombre "Tostaineitor 3000" para que el usuario configure las credenciales.
 * Actualiza el estado del LED según el resultado de la conexión.
 */


void connectToWifiManager() {
  cur_state = state_1; // Estado inicial del LED.
  WiFi.mode(WIFI_STA); // Establece el modo WiFi en Station (cliente), no como punto de acceso.

  connectToWifi_();
 
}

/**
 * @brief Tarea de FreeRTOS para controlar el parpadeo de un LED.
 *
 * Esta tarea hace que un LED (conectado al pin `LED`) parpadee
 * a una velocidad determinada por la variable global `cur_state`.
 * Utiliza `vTaskDelay` para pausas no bloqueantes.
 * @param parameter Puntero a datos de parámetros (no usado en esta tarea).
 */
void led_state(void* parameter) {
  for (;;) { // Bucle infinito de la tarea.
    digitalWrite(LED, HIGH); // Enciende el LED.
    vTaskDelay(pdMS_TO_TICKS(cur_state)); // Espera el tiempo definido por `cur_state`.
    digitalWrite(LED, LOW);  // Apaga el LED.
    vTaskDelay(pdMS_TO_TICKS(cur_state)); // Espera el mismo tiempo.
  }
}

/**
 * @brief Manejador de eventos del servidor WebSocket.
 *
 * Esta función es llamada cada vez que ocurre un evento en el WebSocket (conexión, desconexión, mensaje).
 * Imprime mensajes en el monitor serie para cada tipo de evento.
 * @param num El número de cliente WebSocket.
 * @param type El tipo de evento WebSocket (conectado, desconectado, texto, binario, etc.).
 * @param payload El payload del mensaje recibido (si es un mensaje de texto o binario).
 * @param length La longitud del payload.
 */
void webSocketEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  switch (type) {
    case WStype_CONNECTED: // Evento de cliente conectado.
      Serial.printf("[%u] Conectado!\n", num);
      break;
    case WStype_DISCONNECTED: // Evento de cliente desconectado.
      Serial.printf("[%u] Desconectado!\n", num);
      break;
    case WStype_TEXT: // Evento de mensaje de texto recibido.
      Serial.printf("[%u] Texto recibido: %s\n", num, payload);
      // Aquí se podría añadir lógica para procesar comandos o datos recibidos del cliente.
      break;
    case WStype_BIN: // Evento de mensaje binario recibido.
      Serial.printf("[%u] Datos binarios recibidos\n", num);
      // Aquí se podría añadir lógica para procesar datos binarios.
      break;
    default:
      break;
  }
}

/**
 * @brief Tarea de FreeRTOS para leer la temperatura del termopar MAX6675.
 *
 * Esta tarea se ejecuta repetidamente, leyendo la temperatura del termopar MAX6675
 * en grados Celsius y almacenándola en la variable global `currentTemperatureC`.
 * Imprime la temperatura en el monitor serie.
 * @param parameter Puntero a datos de parámetros (no usado en esta tarea).
 */
void readTemperatureTask(void* parameter) {
  for (;;) { // Bucle infinito de la tarea.
    /*
    // Código comentado para lectura de termistor NTC, no usado con MAX6675.
    int adcValue = analogRead(thermistorPin); // Leer valor ADC
    float voltage = (adcValue * referenceVoltage) / 4095.0; // Calcular voltaje
    float resistance = (voltage * referenceResistor) / (referenceVoltage - voltage); // Calcular resistencia del termistor

    // Calcular temperatura usando la ecuación del parámetro Beta
    float tempK = 1 / (((log(resistance / nominalResistance)) / beta) + (1 / (nominalTemperature + 273.15)));
    */
    currentTemperatureC = thermocouple.readCelsius(); // Lee la temperatura del MAX6675.
    // tempK - 273.15; // Obtener temperatura en Celsius (línea remanente de la lógica del termistor NTC).

    //Serial.printf("Temperatura Actual: %.2f C\n", currentTemperatureC); // Imprime la temperatura.

    vTaskDelay(pdMS_TO_TICKS(200)); // Espera 200ms antes de la siguiente lectura.
  }
}

void show_temp_in_serial(void* parameter) {
  for (;;) { // Bucle infinito de la tarea.
   
    Serial.printf("Temperatura Actual: %.2f C\n", currentTemperatureC); // Imprime la temperatura.

    vTaskDelay(pdMS_TO_TICKS(5000)); // Espera 5 segundos
  }
}

/**
 * @brief Tarea de FreeRTOS para enviar datos de temperatura a travÃ©s de WebSockets.
 *
 * Esta tarea verifica la conexión WiFi y, si hay clientes WebSocket conectados,
 * serializa la temperatura actual (`currentTemperatureC`) en formato JSON
 * y la transmite a todos los clientes.
 * @param parameter Puntero a datos de parámetros (no usado en esta tarea).
 */
void sendWebSocketDataTask(void* parameter) {
  for (;;) { // Bucle infinito de la tarea.
    if (WiFi.isConnected()) { // Solo procede si hay conexión WiFi.
      webSocketsServer.loop(); // Procesa los eventos pendientes del servidor WebSocket.

      // Verifica si hay clientes WebSocket conectados.
      if (webSocketsServer.connectedClients() > 0) {
        StaticJsonDocument<64> doc;         // Crea un documento JSON estático en la pila.
        doc["temp"] = currentTemperatureC;  // Añade el valor de la temperatura al JSON.

        char output[64];                     // Buffer para la cadena JSON serializada.
        serializeJson(doc, output);          // Serializa el documento JSON a una cadena.

        webSocketsServer.broadcastTXT(output); // Transmite la cadena JSON a todos los clientes conectados.
        //Serial.printf("Enviado via WebSocket: %s\n", output); // Imprime el JSON enviado.
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000)); // Espera 1s antes de enviar el siguiente dato.
  }
}

void read_serial(void * params){

  for(;;){
      // Verifica si hay datos disponibles para leer
    if (Serial.available() > 0) {
      // Lee el byte entrante
      char dato = Serial.read();
  
      // Imprime el dato en el monitor serial
      Serial.print("Recibido: ");
      Serial.println(dato);
    }
  }
 
}

// Handle de la tarea de lectura serial
TaskHandle_t SerialReadTaskHandle = NULL;

void serialReadTask(void *pvParameters) {
  //(void) pvParameters; // Desactivar advertencia de parámetro no usado
  String incomingData;

  for (;;) {
    if (Serial.available() > 0) {
      // Lee todos los caracteres disponibles hasta un salto de línea
      incomingData = Serial.readStringUntil('\n');
       // Usa trim() para eliminar cualquier espacio en blanco o salto de linea al final
      incomingData.trim();
      
      // Procesa la cadena de datos
      if (incomingData.length() > 0) {
       
        if (incomingData.equals("temp")){
           Serial.print("temperatura actual:");
           Serial.println(currentTemperatureC);
        }

        if(incomingData.equals("wm_reset")){
          wm.resetSettings();
          Serial.println("wf manager reseted.");
          connectToWifi_();
        }
      }
    }
    
    // Cede el control al planificador para que otras tareas puedan ejecutarse
    vTaskDelay(pdMS_TO_TICKS(10)); // Espera 10ms
  }
}

/**
 * @brief Función de configuración inicial del ESP32.
 *
 * Esta función se ejecuta una vez al inicio del ESP32.
 * Inicializa la comunicación serial, configura pines, crea y lanza las tareas de FreeRTOS,
 * conecta a WiFi (usando WiFiManager), configura mDNS y arranca los servidores HTTP y WebSocket.
 */
void setup() {
  Serial.begin(115200);           // Inicializa la comunicación serial a 115200 baudios.
  pinMode(thermistorPin, INPUT);  // Configura el pin del termistor como entrada (aunque no se usa con MAX6675).
  pinMode(LED, OUTPUT);           // Configura el pin del LED como salida.

  
  cur_state = state_1; // Establece el estado inicial del LED.

  // Crea y lanza la tarea del LED en el núcleo 0.
  xTaskCreatePinnedToCore(
    led_state,            // Función de la tarea.
    "led state task",     // Nombre descriptivo de la tarea.
    2048,                 // Tamaño de la pila en bytes para la tarea.
    NULL,                 // Parámetro que se pasa a la tarea (ninguno en este caso).
    1,                    // Prioridad de la tarea (cuanto mayor, más prioridad).
    &ledStateTaskHandle,  // Handle de la tarea, para poder referenciarla.
    0                     // Núcleo donde se ejecutará la tarea (núcleo 0).
  );

   // Crea y lanza la tarea del LED en el núcleo 0.
 if(false){
    xTaskCreatePinnedToCore(
    show_temp_in_serial,  // Función de la tarea.
    "temp in serial",     // Nombre descriptivo de la tarea.
    2048,                 // Tamaño de la pila en bytes para la tarea.
    NULL,                 // Parámetro que se pasa a la tarea (ninguno en este caso).
    1,                    // Prioridad de la tarea (cuanto mayor, más prioridad).
    &temp_in_serial_handle,// Handle de la tarea, para poder referenciarla.
    0                     // Núcleo donde se ejecutará la tarea (núcleo 0).
  );
 }

    // Crea la tarea de lectura serial
  xTaskCreatePinnedToCore(
    serialReadTask,          // Función de la tarea
    "SerialRead",            // Nombre de la tarea (para depuración)
    2048,                     // Tamaño de la pila de la tarea
    NULL,                    // Parámetros de la tarea
    2,                       // Prioridad de la tarea
    &SerialReadTaskHandle,    // Handle de la tarea,
    0
  );



  // connectToWiFi(); // Opción alternativa para conectar a WiFi (usando SSID/password fijo).
  connectToWifiManager(); // Conecta a WiFi usando WiFiManager (preferido para flexibilidad).

  // Inicializa el servicio mDNS con el nombre de host "esp32".
  // Esto permite acceder al ESP32 por "http://esp32.local" en navegadores.
  if (!MDNS.begin("esp32")) {
    Serial.println("Error setting up MDNS responder!"); // Mensaje de error si mDNS falla.
    while (1) { // Bucle infinito para detener la ejecución si hay un error crítico de mDNS.
      delay(1000);
    }
  }
  Serial.println("mDNS responder started");

  // Añade servicios al mDNS para que sean descubribles en la red.
  MDNS.addService("http", "tcp", 81);  // Servicio HTTP en el puerto 81 (usado por WebSockets).

  webSocketsServer.begin();                  // Inicia el servidor WebSocket.
  webSocketsServer.onEvent(webSocketEvent);  // Registra el manejador de eventos para el WebSocket.



  // Crea y lanza la tarea de lectura de temperatura en el núcleo 0.
  xTaskCreatePinnedToCore(
    readTemperatureTask,  // Función de la tarea.
    "Read Temp Task",     // Nombre de la tarea.
    2048,                 // Tamaño de la pila.
    NULL,                 // Parámetro.
    1,                    // Prioridad.
    &tempReadTaskHandle,  // Handle de la tarea.
    0                     // Núcleo 0.
  );

  // Crea y lanza la tarea de envío de datos WebSocket en el núcleo 1.
  xTaskCreatePinnedToCore(
    sendWebSocketDataTask,     // Función de la tarea.
    "Send WebSocket Task",     // Nombre de la tarea.
    4096,                      // Tamaño de la pila (aumentado para WebSockets, que pueden requerir más memoria).
    NULL,                      // Parámetro.
    1,                         // Prioridad.
    &websocketSendTaskHandle,  // Handle de la tarea.
    1                          // Núcleo 1.
  );
  cur_state = state_6; // Actualiza el estado del LED a "operación estable".
}

/**
 * @brief Bucle principal de Arduino.
 *
 * En este proyecto, el `loop()` está prácticamente vacío porque la mayor parte de la lógica
 * y el procesamiento se manejan mediante las tareas de FreeRTOS.
 * Es crucial llamar a `webSocketsServer.loop()` y `server.handleClient()`
 * para procesar los eventos de red de los servidores WebSocket y HTTP, respectivamente.
 * Esto asegura que los servidores respondan a las solicitudes entrantes.
 */

void loop() {
  webSocketsServer.loop();  // Procesar eventos del servidor WebSocket.
  // El resto del loop está vacío porque las tareas de FreeRTOS manejan la lógica principal.
  // Las tareas se ejecutan de forma independiente en sus núcleos asignados.
  // vTaskDelay(pdMS_TO_TICKS(5000)); // Esto es un retraso bloqueante, no se recomienda en un loop con FreeRTOS.
}
