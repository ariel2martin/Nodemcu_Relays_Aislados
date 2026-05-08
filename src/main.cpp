
// Atencion, los relays de 2 modulos ae activan con 0,   significa que la posicion con 1 es la misma que en alta impedancia
// ls relays de 1 modulo sí se activan con 1
// este codigo es para 2 relays y para que quede intuitivo del lado del usuario cambié los 0 por 1
// ej http://192.168.1.43/control?relayB=si   enciende mandadndo 0

// no usar GPIO15 porque al encender el nodemcu de alta impedancia pasa a cero y luego 1, hace un destello

// para configurar el repetidor por primera vez:192.168.2.222 y muestra una pagina html creada con este codigo
//  aqui se configura el SSID-pass al que se conecta y con cual SSID-pass repite.
//  conectado al access point se accede al servidor web via 192.168.2.222   y conectado al wifi principal se accede al server web via la ip dinamica que éste le asignó
//  en ese servidor web escucha /status y /control

// el reloj se muestra con un efecto de barrido, evité usar delay() porque atrapa al procesador del esp8266, en su lugar uso contadores como variables globales que se incrementan en cada LOOP

// para que littlefs encuentre los archivos, ponerlos en una carpeta data y subirlos al dispositivo en forma independiente con pio run --target uploadfs o con el menu Upload Filesystem Image dentro de la extension Platformio

// pins del ESP8266 donde se conectan los relays
const int relayA = 13;
const int relayB = 0; // pata 4 lado izquierdo relayB = 10
#include <LittleFS.h>
#include <TimeLib.h>
#include <ESP8266WiFi.h>
#include <DNSServer.h> //para hacer captive portal
#include <ESP8266WebServer.h>
// SERVER
const byte DNS_PORT = 53;
DNSServer dnsServer;
ESP8266WebServer server(80);
String content;
String web;
int intento = 0;
#define ssid "Bomba y riego"
#define password "Spockenlapile"
#define sta_ssid "Mouse"
#define sta_password "lamartin"
bool modoAP = false;

// #include <lwip/napt.h>
// #include <lwip/dns.h>
// #include <LwipDhcpServer.h>
#define NAPT 1000
#define NAPT_PORT 10

/// #include <NTPClock.h> // en el archivo NTPClock.cpp hay que cambiar por NTPClient timeClient(ntpUDP, "0.ar.pool.ntp.org",  (-3 * 3600), 60000);
// pins del ESP8266 (Digital Pins)
/// NTPClock &ntpclock = NTPClock::getInstance();

#include <WiFiUdp.h>
#include <NTPClient.h>
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "0.ar.pool.ntp.org", -3 * 3600, 60000);
unsigned long ultimaActualizacionNTP = 0;
#define INTERVALO_NTP 3600000UL

#include <TM1637Display.h>
#define CLK D6
#define DIO D5
TM1637Display display(CLK, DIO);
int que_se_ve = 1; // 1 muestra hora, 2 status
// que tan rapido se ve el efecto del barrido al mostrar la hora en el display
#define frecuencia_barrido 50 // cuanto menor es mas frecuente.
#define velocidad_barrido 200
unsigned int contador_de_loop = 1;
unsigned long aux_frecuencia_barrido = 1; // se incrementa en cada LOOP (que ocurre aprox cada segundo segun las tareas que realiza) al llegar a la variable frecuencia_barrido se produce el barrido
unsigned int contador_para_barrido = 1;
bool barrido_en_proceso = 0;
// variables que son globales para tener un mejor efecto de transicion del barrido del reloj sin usar delay()
uint8_t TM1637[] = {0, 0, 0, 0};    // esta variable tiene el display actual
uint8_t auxTM1637[] = {0, 0, 0, 0}; // es lo proximo que se mostrará

// para el efecto de barrido en el display, las defino aqui para que sea mas rapido que definirla en cada loop
const uint8_t barrido[] = {
    SEG_F | SEG_E,
    SEG_F | SEG_E | SEG_A | SEG_G | SEG_D,
    SEG_F | SEG_E | SEG_A | SEG_G | SEG_D | SEG_B | SEG_C};
unsigned int numero = 0;
unsigned int barra = 0;
// FIN para el efecto de barrido en el display, las defino aqui para que sea mas rapido que definirla en cada loop

String auxHora = "00";
String auxMinuto = "00";
String prog_enciendeA = "9999";
String prog_enciendeB = "9999";
String prog_apagaA = "9999";
String prog_apagaB = "9999";
String prog_timerA = "9999";
String prog_timerB = "9999";

const uint8_t texto_si[] = {
    SEG_A | SEG_F | SEG_G | SEG_C | SEG_D,
    SEG_E,
};
const uint8_t texto_no[] = {
    SEG_F | SEG_G | SEG_C | SEG_E,
    SEG_D | SEG_G | SEG_C | SEG_E,
};

void queSeVea()
{
  contador_para_barrido++;

  if (contador_para_barrido >= velocidad_barrido)
  {
    // Serial.printf("numero: %d barra:%d barrido:%d\n", numero, barra,barrido_en_proceso);
    contador_para_barrido = 1;

    TM1637[numero] = auxTM1637[numero] & barrido[barra];
    if (numero == 2) // esto es para lograr el efecto en los dos puntitos que estan en el medio de los 4 numeros del display
    {
      TM1637[1] = TM1637[1] | SEG_DP;
    }
    display.setSegments(TM1637);

    barra++;
    if (barra >= 3)
    {
      barra = 0;
      numero++;
    }
    if (numero >= 4)
    {
      numero = 0;
      barrido_en_proceso = 0;
    }
  }
}

String concero(int digit)
{
  String dt = String("0") + digit;
  return dt.substring(dt.length() - 2);
}

void muestrahora()
{
  auxHora = concero(hour());     // ntpclock.getTime("hour");
  auxMinuto = concero(minute()); // ntpclock.getTime("minute");
  auxTM1637[0] = display.encodeDigit(auxHora[0]);
  auxTM1637[1] = display.encodeDigit(auxHora[1]) | SEG_DP;
  auxTM1637[2] = display.encodeDigit(auxMinuto[0]);
  auxTM1637[3] = display.encodeDigit(auxMinuto[1]);

  barrido_en_proceso = 1;
}

void muestrastatus()
{
  if (digitalRead(relayA))
  {
    auxTM1637[0] = texto_no[0];
    auxTM1637[1] = texto_no[1];
  }
  else
  {
    auxTM1637[0] = texto_si[0];
    auxTM1637[1] = texto_si[1];
  }
  if (digitalRead(relayB))
  {
    auxTM1637[2] = texto_no[0];
    auxTM1637[3] = texto_no[1];
  }
  else
  {
    auxTM1637[2] = texto_si[0];
    auxTM1637[3] = texto_si[1];
  }

  barrido_en_proceso = 1;
}

void agendado()
{

  if (digitalRead(relayA) & (auxHora[0] == prog_enciendeA[0]) & (auxHora[1] == prog_enciendeA[1]) & (auxMinuto[0] == prog_enciendeA[2]) & (auxMinuto[1] == prog_enciendeA[3]))
  {
    digitalWrite(relayA, 0);
    muestrastatus();
    que_se_ve = 2;
  }
  if (digitalRead(relayB) & (auxHora[0] == prog_enciendeB[0]) & (auxHora[1] == prog_enciendeB[1]) & (auxMinuto[0] == prog_enciendeB[2]) & (auxMinuto[1] == prog_enciendeB[3]))
  {
    digitalWrite(relayB, 0);
    muestrastatus();
    que_se_ve = 2;
  }

  if (!digitalRead(relayA) & (auxHora[0] == prog_apagaA[0]) & (auxHora[1] == prog_apagaA[1]) & (auxMinuto[0] == prog_apagaA[2]) & (auxMinuto[1] == prog_apagaA[3]))
  {
    digitalWrite(relayA, 1);
    muestrastatus();
    que_se_ve = 2;
  }
  if (!digitalRead(relayB) & (auxHora[0] == prog_apagaB[0]) & (auxHora[1] == prog_apagaB[1]) & (auxMinuto[0] == prog_apagaB[2]) & (auxMinuto[1] == prog_apagaB[3]))
  {
    digitalWrite(relayB, 1);
    muestrastatus();
    que_se_ve = 2;
  }

  if (!digitalRead(relayA) & (auxHora[0] == prog_timerA[0]) & (auxHora[1] == prog_timerA[1]) & (auxMinuto[0] == prog_timerA[2]) & (auxMinuto[1] == prog_timerA[3]))
  {
    digitalWrite(relayA, 1);
    muestrastatus();
    que_se_ve = 2;
    prog_timerA = "9999";
  }
  if (!digitalRead(relayB) & (auxHora[0] == prog_timerB[0]) & (auxHora[1] == prog_timerB[1]) & (auxMinuto[0] == prog_timerB[2]) & (auxMinuto[1] == prog_timerB[3]))
  {
    digitalWrite(relayB, 1);
    muestrastatus();
    que_se_ve = 2;
    prog_timerB = "9999";
  }
}

void handleNotFound()
{
  if (modoAP && server.uri() != "/") {
    server.sendHeader("Location", "http://192.168.1.1/", true);
    server.send(302, "text/plain", "");
  } else {
    server.send(404, "text/plain", "Pagina no disponible");
  }
}

void handlestatus()
{
  String message = "{\"relayA\":";
  message += !digitalRead(relayA);
  message += ",\"relayB\":";
  message += !digitalRead(relayB);
  message += ",\"hora\":";
  message += "\"" + auxHora + ":" + auxMinuto + "\"";
  message += ",\"prog_enciendeA\":";
  message += "\"" + prog_enciendeA + "\"";
  message += ",\"prog_enciendeB\":";
  message += "\"" + prog_enciendeB + "\"";
  message += ",\"prog_apagaA\":";
  message += "\"" + prog_apagaA + "\"";
  message += ",\"prog_apagaB\":";
  message += "\"" + prog_apagaB + "\"";
  message += ",\"prog_timerA\":";
  message += "\"" + prog_timerA + "\"";
  message += ",\"prog_timerB\":";
  message += "\"" + prog_timerB + "\"";
  message += "}";

  server.send(200, "application/json", message);
  que_se_ve = 2;
}

void handlecontrol()
{

  // String message = "URI: ";
  // message += server.uri();
  // message += "\nMethod: ";
  // message += (server.method() == HTTP_GET) ? "GET" : "POST";
  // message += "\nArguments: ";
  // message += server.args();
  // message += "\n";
  for (uint8_t i = 0; i < server.args(); i++)
  {
    // message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
    if (server.argName(i) == "relayA")
    {
      if (server.arg(i) == "si")
      {
        digitalWrite(relayA, 0);
      }
      if (server.arg(i) == "no")
      {
        digitalWrite(relayA, 1);
      }
    }
    if (server.argName(i) == "relayB")
    {
      if (server.arg(i) == "si")
      {
        digitalWrite(relayB, 0);
      }
      if (server.arg(i) == "no")
      {
        digitalWrite(relayB, 1);
      }
    }
  }
  muestrastatus();
  handlestatus();
}

void handleagendar()
{
  String cual;
  String inicio;
  String fin;
  for (uint8_t i = 0; i < server.args(); i++)
  {
    // message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
    if (server.argName(i) == "relay")
    {
      cual = server.arg(i);
    }
    if (server.argName(i) == "inicio")
    {
      inicio = server.arg(i);
    }
    if (server.argName(i) == "fin")
    {
      fin = server.arg(i);
    }
  }
  if (cual == "A")
  {
    prog_enciendeA = inicio;
    prog_apagaA = fin;
  }
  if (cual == "B")
  {
    prog_enciendeB = inicio;
    prog_apagaB = fin;
  }
  handlestatus();
}

void handletimer()
{
  String cual;
  String fin;
  for (uint8_t i = 0; i < server.args(); i++)
  {
    // message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
    if (server.argName(i) == "relay")
    {
      cual = server.arg(i);
    }

    if (server.argName(i) == "fin")
    {
      fin = server.arg(i);
    }
  }
  if (cual == "A")
  {
    digitalWrite(relayA, 0);
    prog_timerA = fin;
  }
  if (cual == "B")
  {
    digitalWrite(relayB, 0);
    prog_timerB = fin;
  }
  handlestatus();
}

int stoi(String s)
{

  int i = 0;
  for (char c : s)
  {
    if (c >= '0' && c <= '9')
    {
      i = i * 10 + (c - '0');
    }
  }

  return i;
}

void handleponehora()
{
  String hora;
  String min;
  String seg;
  for (uint8_t i = 0; i < server.args(); i++)
  {
    // message += " " + server.argName(i) + ": " + server.arg(i) + "\n";
    if (server.argName(i) == "hora")
    {
      hora = server.arg(i);
    }

    if (server.argName(i) == "min")
    {
      min = server.arg(i);
    }
    if (server.argName(i) == "seg")
    {
      seg = server.arg(i);
    }
  }

  setTime(stoi(hora), stoi(min), stoi(seg), 1, 10, 2023);
  muestrahora();
  server.send(200, "application/json", "");
}

void serverconfig()
{
  server.enableCORS(true);
  server.begin();

  server.on("/control", handlecontrol);
  server.on("/status", handlestatus);
  server.on("/agendar", handleagendar);
  server.on("/timer", handletimer);
  server.on("/ponehora", handleponehora);

  LittleFS.begin();

  server.on("/", HTTPMethod::HTTP_GET, []()
            {
      File file = LittleFS.open("/index.html", "r");
      if (!file) {
        server.send(404, "text/plain", "index.html no encontrado");
      } else {
        server.streamFile(file, "text/html");
        file.close();
      } });

  server.serveStatic("/favicon.ico", LittleFS, "/favicon.ico");
  server.serveStatic("/", LittleFS, "/");

  server.onNotFound(handleNotFound);
}

void conectarse()
{
  WiFi.setPhyMode(WIFI_PHY_MODE_11N);
  WiFi.mode(WIFI_STA);
  WiFi.config(
      IPAddress(192, 168, 1, 99),
      IPAddress(192, 168, 1, 1),
      IPAddress(255, 255, 255, 0),
      IPAddress(8, 8, 8, 8));
  WiFi.begin(sta_ssid, sta_password);

  Serial.printf("Intentando conectar a '%s'...\n", sta_ssid);
  int count = 0;
  while (count < 15 && WiFi.status() != WL_CONNECTED)
  {
    delay(1000);
    count++;
    display.showNumberDec(count, false);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED)
  {
    Serial.printf("\nConectado! IP: %s\n", WiFi.localIP().toString().c_str());
    modoAP = false;
    timeClient.begin();
    if (timeClient.forceUpdate()) {
      setTime(timeClient.getEpochTime());
      Serial.printf("Hora NTP sincronizada: %02d:%02d\n", hour(), minute());
    }
  }
  else
  {
    Serial.println("\nNo se pudo conectar. Levantando AP...");
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(
        IPAddress(192, 168, 1, 1),
        IPAddress(192, 168, 1, 1),
        IPAddress(255, 255, 0, 0));
    while (!WiFi.softAP(ssid, password))
    {
      Serial.print(".");
      delay(100);
    }
    dnsServer.start(DNS_PORT, "*", IPAddress(192, 168, 1, 1));
    Serial.printf("AP '%s' iniciado. IP: %s\n", ssid, WiFi.softAPIP().toString().c_str());
    modoAP = true;
  }

  serverconfig();
}

void setup()
{
  pinMode(relayA, OUTPUT);
  digitalWrite(relayA, 1);
  pinMode(relayB, OUTPUT);
  digitalWrite(relayB, 1);
  Serial.begin(921600);
  display.setBrightness(2, true); // el brillo va de 0 a 3        false signiica apagado
  setTime(11, 11, 0, 19, 3, 2022);
  conectarse();
}

void loop()
{
  if (modoAP)
    dnsServer.processNextRequest();
  server.handleClient();

  if (!modoAP && millis() - ultimaActualizacionNTP >= INTERVALO_NTP) {
    ultimaActualizacionNTP = millis();
    if (timeClient.update())
      setTime(timeClient.getEpochTime());
  }

  if (barrido_en_proceso == 1)
  {
    queSeVea();
  }
  else
  {
    /// ntpclock.update(); // tal vez no sea necesario actualizarlo tan seguido

    aux_frecuencia_barrido++; // LOOP se repite, en vez de usar delay() pongo este contador
    if (aux_frecuencia_barrido >= frecuencia_barrido * 1000)
    {
      aux_frecuencia_barrido = 1;

      if (que_se_ve == 1)
      {
        muestrahora();
      }
      if (que_se_ve == 2)
      {
        muestrastatus();
        contador_de_loop++;
        if (contador_de_loop > 4) // muestra status un tiempo, luego vuelve a la hora
        {
          contador_de_loop = 1;
          que_se_ve = 1;
        }
      }
    }
  }
  agendado();
}