#include <WiFi.h>
#include <ESP_Mail_Client.h>
#include <time.h>
#include <Keypad.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_AMG88xx.h>   // 🔹 Librería del sensor térmico

// ======================== CONFIGURACIÓN OLED ========================
#define ANCHO_PANTALLA 128
#define ALTO_PANTALLA 64
Adafruit_SSD1306 display(ANCHO_PANTALLA, ALTO_PANTALLA, &Wire, -1);

// ======================== CONFIGURACIÓN WIFI Y MAIL ========================
const char *WIFI_SSID = "prueba";
const char *WIFI_PASSWORD = "12345678";

#define SMTP_HOST "smtp.gmail.com"
#define SMTP_PORT 465
#define AUTHOR_EMAIL "jacha.tech19@gmail.com"
#define AUTHOR_PASSWORD "jlonmpqnxlxjhaey"
#define RECIPIENT_EMAIL "hokal2712@gmail.com"

SMTPSession smtp;

// ======================== CONFIGURACIÓN SERVIDOR FLASK ========================
const char* SERVER_URL = "http://192.168.90.242:5000/verificar";

// ======================== RELE ========================
const int relePin=13;
int estadorele=LOW;

// ======================== CONFIGURACIÓN DEL TECLADO ========================
const byte FILAS = 4;
const byte COLUMNAS = 4;
char teclas[FILAS][COLUMNAS] = {
  { '1','2','3','A' },
  { '4','5','6','B' },
  { '7','8','9','C' },
  { '*','0','#','D' }
};
byte pinesFilas[FILAS]    = { 19, 18, 5, 17 };        
byte pinesColumnas[COLUMNAS] = { 16, 4, 26, 15 };
Keypad teclado = Keypad(makeKeymap(teclas), pinesFilas, pinesColumnas, FILAS, COLUMNAS);

// ======================== SENSOR TERMICO AMG8833 ========================
// 🔹 SDA = 27, SCL = 14
TwoWire I2C_AMG = TwoWire(1);
Adafruit_AMG88xx amg;
float pixels[64];

// ======================== VARIABLES ========================
String texto = "";

// ======================== PROTOTIPOS ========================
void sendEmail(const String &subject, const String &messageBody);
void smtpCallback(SMTP_Status status);
bool verificarContrasena(String contrasena, bool &accesoCorrecto, String &nombreUsuario);
void mostrarInicio();
void mostrarContrasena(String texto);
void mostrarMensaje(const String &mensaje);
void mostrarMensajeingreso(const String &mensaje);
void mostrarMensajedenegado(const String &mensaje);
bool verificarTemperatura();

// ======================== SETUP ========================
void setup() {
  Serial.begin(115200);
  delay(100);

  // OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("No se pudo inicializar la pantalla OLED");
    while (true);
  }
  mostrarInicio();

  // WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(400);
  }
  Serial.println();
  Serial.print("WiFi conectada. IP: ");
  Serial.println(WiFi.localIP());

  pinMode(relePin, OUTPUT);

  // 🔹 Inicializar bus I2C del sensor térmico (SDA=27, SCL=14)
  I2C_AMG.begin(27, 14, 400000);

  // 🔹 Inicializar sensor térmico
  if (!amg.begin(0x69, &I2C_AMG)) {
    Serial.println("No se pudo inicializar el sensor AMG8833");
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(5, 25);
    display.println("Error sensor termico");
    display.display();
    while (true);
  }

  configTime(-4 * 3600, 0, "pool.ntp.org", "time.nist.gov");
  MailClient.networkReconnect(true);
  smtp.debug(1);
  smtp.callback(smtpCallback);
}

// ======================== LOOP ========================
void loop() {
  char key = teclado.getKey();
  if (key != NO_KEY) {
    Serial.print("Tecla: ");
    Serial.println(key);

    if (key == 'D') {  
      if (texto.length() > 0) {
        bool accesoCorrecto = false;
        String nombreUsuario = "";

        if (verificarContrasena(texto, accesoCorrecto, nombreUsuario)) {
          if (accesoCorrecto) {
            // 🔹 Etapa: medir temperatura
            display.clearDisplay();
            display.setTextSize(1);
            display.setTextColor(SSD1306_WHITE);
            display.setCursor(10, 20);
            display.println("Acerque la muneca");
            display.setCursor(25, 35);
            display.println("al sensor...");
            display.display();

            delay(2000); // Espera 2 segundos

            bool temperaturaOK = verificarTemperatura();
  
            if (temperaturaOK) {
              mostrarMensajeingreso("Bienvenido");
              digitalWrite(relePin, HIGH);
              estadorele=HIGH;
              delay(7000);
              digitalWrite(relePin, LOW);
              estadorele=LOW;




            } else {
              mostrarMensajedenegado("Alta Temp");
              sendEmail("Acceso denegado", "Usuario: " + nombreUsuario + " tiene temperatura fuera del rango.");
            }
          } else {
            mostrarMensajedenegado("Clave Incorrecta");
            sendEmail("Clave incorrecta", "Intento fallido de acceso con clave: " + texto);
          }
        } else {
          mostrarMensaje("Error servidor");
        }

        texto = "";
        delay(3000);
        mostrarInicio();
      }
    }
    else if (key == 'C') {  
      if (texto.length() > 0) texto.remove(texto.length() - 1);
      mostrarContrasena(texto);
    }
    else {  
      texto += key;
      mostrarContrasena(texto);
    }
  }
}

// ======================== FUNCIONES DE PANTALLA ========================
void mostrarInicio() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(10, 15);
  display.println("Ingrese");
  display.setCursor(15, 35);
  display.println("la clave");
  display.display();
}

void mostrarContrasena(String texto) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 10);
  display.println("Clave:");
  display.setCursor(0, 30);
  for (int i = 0; i < texto.length(); i++) display.print("*");
  display.display();
}

void mostrarMensaje(const String &mensaje) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 25);
  display.println(mensaje);
  display.display();
}

void mostrarMensajeingreso(const String &mensaje) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 25);
  display.println(mensaje);
  display.display();
}

void mostrarMensajedenegado(const String &mensaje) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(5, 25);
  display.println(mensaje);
  display.display();
}

// ======================== SENSOR TERMICO ========================
bool verificarTemperatura() {
  unsigned long inicio = millis();
  float suma = 0;
  int contador = 0;
  bool deteccionValida = false;

  Serial.println("Esperando temperatura > 30°C para iniciar medición...");

  // Esperar hasta detectar temperatura > 30°C
  while (!deteccionValida) {
    amg.readPixels(pixels);
    float sumaFrame = 0;
    for (int i = 0; i < 64; i++) sumaFrame += pixels[i];
    float promedioFrame = sumaFrame / 64.0;

    if (promedioFrame > 30.0) {
      deteccionValida = true;
      Serial.println("Temperatura detectada, iniciando medición...");
      break;
    }

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(5, 25);
    display.println("Esperando...");
    display.display();

    delay(500);
  }

  // Tomar mediciones durante 5 segundos
  inicio = millis();
  while (millis() - inicio < 5000) {
    amg.readPixels(pixels);
    float sumaFrame = 0;
    for (int i = 0; i < 64; i++) sumaFrame += pixels[i];
    float promedioFrame = sumaFrame / 64.0;
    suma += promedioFrame;
    contador++;

    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 10);
    display.println("Midiendo temp...");
    display.setCursor(10, 30);
    display.print(promedioFrame, 1);
    display.println(" C");
    display.display();

    Serial.print("Frame: ");
    Serial.println(promedioFrame);
    delay(500);
  }

  float promedio = suma / contador;
  Serial.print("Promedio total: ");
  Serial.println(promedio);

  // Validar rango de acceso
  if (promedio >= 30.0 && promedio <= 37.5) {
    return true;
  } else {
    return false;
  }
}

// ======================== SERVIDOR Y MAIL ========================
bool verificarContrasena(String contrasena, bool &accesoCorrecto, String &nombreUsuario) {
  if (WiFi.status() != WL_CONNECTED) return false;
  HTTPClient http;
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");

  String json = "{\"contraseña\":\"" + contrasena + "\"}";
  int httpResponseCode = http.POST(json);

  if (httpResponseCode == 200) {
    String payload = http.getString();
    StaticJsonDocument<200> doc;
    if (!deserializeJson(doc, payload)) {
      const char* resultado = doc["resultado"];
      if (strcmp(resultado, "correcto") == 0) {
        accesoCorrecto = true;
        nombreUsuario = String(doc["nombre"]);
      } else {
        accesoCorrecto = false;
      }
      http.end();
      return true;
    }
  }
  http.end();
  return false;
}

void sendEmail(const String &subject, const String &messageBody) {
  ESP_Mail_Session session;
  session.server.host_name = SMTP_HOST;
  session.server.port = SMTP_PORT;
  session.login.email = AUTHOR_EMAIL;
  session.login.password = AUTHOR_PASSWORD;

  SMTP_Message message;
  message.sender.name = "ESP32";
  message.sender.email = AUTHOR_EMAIL;
  message.subject = subject;
  message.addRecipient(F("Destinatario"), RECIPIENT_EMAIL);
  message.text.content = messageBody.c_str();
  MailClient.sendMail(&smtp, &message);
}

void smtpCallback(SMTP_Status status) {
  Serial.println(status.info());
}

