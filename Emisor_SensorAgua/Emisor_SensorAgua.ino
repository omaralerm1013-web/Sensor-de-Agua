//emisor

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

// Pines del NRF24L01
#define CE_PIN 9
#define CSN_PIN 10

// Pin del sensor de agua (analógico)
#define SENSOR_AGUA_PIN A0

// LED indicador (opcional)
#define LED_STATUS 3

// Variable con la dirección del canal
byte direccion[5] = {‘c’,‘a’,‘n’,‘a’,‘l’};

// Creamos el objeto radio (NRF24L01)
RF24 radio(CE_PIN, CSN_PIN);

// Estructura para los datos a enviar
struct DatosEnviar {
int valorSensor;         // Valor crudo del sensor (0-1023)
float porcentajeLleno;   // Porcentaje de llenado estimado
int nivelAgua;           // Nivel: 0=Vacío, 1=Bajo, 2=Medio, 3=Alto
bool alertaNivelBajo;    // Alerta si el nivel es bajo
String estado;           // “VACIO”, “BAJO”, “MEDIO”, “ALTO”
} datos;

// Calibración del sensor (ajusta estos valores según tu sensor)
const int VALOR_SECO = 0;        // Valor cuando NO hay agua
const int VALOR_MINIMO = 100;    // Valor mínimo para detectar agua
const int VALOR_BAJO = 300;      // Umbral para nivel bajo
const int VALOR_MEDIO = 500;     // Umbral para nivel medio
const int VALOR_ALTO = 700;      // Umbral para nivel alto (casi lleno)
const int VALOR_MAXIMO = 1023;   // Valor máximo posible

// Variables de control
bool nrfConectado = false;
unsigned long ultimaVerificacion = 0;
const unsigned long intervaloVerificacion = 5000;
unsigned long contadorEnvios = 0;
unsigned long contadorLecturas = 0;

void setup()
{
// Configuramos los pines
pinMode(SENSOR_AGUA_PIN, INPUT);
pinMode(LED_STATUS, OUTPUT);

// Inicializamos el puerto serie
Serial.begin(9600);
Serial.println(”===============================================”);
Serial.println(”  SISTEMA DE MONITOREO DE NIVEL DE AGUA”);
Serial.println(”  Sensor: Resistivo + Transmisor NRF24L01”);
Serial.println(”===============================================”);

// Delay inicial para estabilización
delay(100);

// Verificamos la conexión del NRF24L01
verificarNRF24();

// Si está conectado, configuramos
if (nrfConectado) {
configurarNRF24();
}

Serial.println(”\n— CALIBRACIÓN DEL SENSOR —”);
Serial.println(“Valores de referencia:”);
Serial.print(”  Seco: < “);
Serial.println(VALOR_MINIMO);
Serial.print(”  Bajo: “);
Serial.print(VALOR_MINIMO);
Serial.print(” - “);
Serial.println(VALOR_BAJO);
Serial.print(”  Medio: “);
Serial.print(VALOR_BAJO);
Serial.print(” - “);
Serial.println(VALOR_MEDIO);
Serial.print(”  Alto: “);
Serial.print(VALOR_MEDIO);
Serial.print(” - “);
Serial.println(VALOR_ALTO);
Serial.print(”  Lleno: > “);
Serial.println(VALOR_ALTO);
Serial.println(”================================\n”);

Serial.println(”— ESTADO INICIAL —”);
mostrarEstado();
Serial.println(”======================\n”);

if (nrfConectado) {
Serial.println(“✓ Sistema iniciado - Midiendo nivel de agua…\n”);
}
}

void loop()
{
// Verificación periódica del sistema
if (millis() - ultimaVerificacion >= intervaloVerificacion) {
ultimaVerificacion = millis();
verificarSistema();
mostrarEstadisticas();
}

// Leemos el sensor (promediamos 5 lecturas para estabilidad)
int valorSensor = leerSensorPromedio();
contadorLecturas++;

// Calculamos el nivel de agua
calcularNivelAgua(valorSensor);

// Solo enviamos datos si el NRF está conectado
if (nrfConectado) {
// Indicador LED según nivel
if (datos.alertaNivelBajo) {
digitalWrite(LED_STATUS, !digitalRead(LED_STATUS)); // Parpadea
} else if (datos.nivelAgua >= 2) {
digitalWrite(LED_STATUS, HIGH); // Encendido fijo si hay buen nivel
} else {
digitalWrite(LED_STATUS, LOW);
}


// CRÍTICO: Mantenemos el radio activo
radio.powerUp();
delayMicroseconds(150);

// Limpiamos buffers ANTES de enviar
radio.flush_tx();
radio.flush_rx();

// Enviamos los datos
radio.setAutoAck(false);
bool enviado = radio.write(&datos, sizeof(datos));
radio.setAutoAck(true);

contadorEnvios++;

// Mostramos información (cada 10 lecturas o si hay alerta)
if (contadorLecturas % 10 == 0 || datos.alertaNivelBajo) {
  Serial.print("✓ #");
  Serial.print(contadorEnvios);
  Serial.print(" | Valor: ");
  if (valorSensor < 100) Serial.print(" ");
  if (valorSensor < 10) Serial.print(" ");
  Serial.print(valorSensor);
  Serial.print(" | Nivel: ");
  Serial.print(datos.porcentajeLleno, 0);
  Serial.print("% | Estado: ");
  Serial.print(getNombreEstado(datos.nivelAgua));
  
  if (datos.alertaNivelBajo) {
    Serial.print(" ⚠ ALERTA!");
  }
  Serial.println();
}

// Reinicio preventivo cada 200 envíos
if (contadorEnvios % 200 == 0) {
  Serial.println("⟳ Mantenimiento preventivo...");
  radio.flush_tx();
  radio.flush_rx();
}


} else {
// Sistema no listo
Serial.println(“⚠ NRF24L01 no conectado”);
digitalWrite(LED_STATUS, HIGH);
delay(100);
digitalWrite(LED_STATUS, LOW);
}

delay(500);  // Medimos cada 500ms
}

// Función para leer el sensor con promedio
int leerSensorPromedio() {
long suma = 0;
const int numLecturas = 5;

for (int i = 0; i < numLecturas; i++) {
suma += analogRead(SENSOR_AGUA_PIN);
delay(10);
}

return suma / numLecturas;
}

// Función para calcular el nivel de agua
void calcularNivelAgua(int valorSensor) {
datos.valorSensor = valorSensor;

// Determinamos el nivel
if (valorSensor < VALOR_MINIMO) {
// VACÍO
datos.nivelAgua = 0;
datos.porcentajeLleno = 0;
datos.alertaNivelBajo = true;
}
else if (valorSensor < VALOR_BAJO) {
// BAJO
datos.nivelAgua = 1;
datos.porcentajeLleno = map(valorSensor, VALOR_MINIMO, VALOR_BAJO, 1, 33);
datos.alertaNivelBajo = true;
}
else if (valorSensor < VALOR_MEDIO) {
// MEDIO
datos.nivelAgua = 2;
datos.porcentajeLleno = map(valorSensor, VALOR_BAJO, VALOR_MEDIO, 34, 66);
datos.alertaNivelBajo = false;
}
else if (valorSensor < VALOR_ALTO) {
// ALTO
datos.nivelAgua = 3;
datos.porcentajeLleno = map(valorSensor, VALOR_MEDIO, VALOR_ALTO, 67, 99);
datos.alertaNivelBajo = false;
}
else {
// LLENO
datos.nivelAgua = 3;
datos.porcentajeLleno = 100;
datos.alertaNivelBajo = false;
}
}

// Función para obtener nombre del estado
String getNombreEstado(int nivel) {
switch(nivel) {
case 0: return “VACIO “;
case 1: return “BAJO  “;
case 2: return “MEDIO “;
case 3: return “ALTO  “;
default: return “ERROR “;
}
}

// Función para verificar conexión del NRF24L01
void verificarNRF24() {
Serial.print(“Verificando NRF24L01… “);

delay(100);

if (radio.begin()) {
delay(50);
radio.setChannel(76);
delay(10);


if (radio.getChannel() == 76) {
  Serial.println("✓ CONECTADO Y FUNCIONANDO");
  nrfConectado = true;
} else {
  Serial.println("✗ ERROR - Módulo no responde");
  nrfConectado = false;
}


} else {
Serial.println(“✗ ERROR - No se detecta el módulo”);
nrfConectado = false;
}
}

// Función para configurar el NRF24L01
void configurarNRF24() {
Serial.println(”\nConfigurando NRF24L01…”);

radio.powerDown();
delay(100);
radio.powerUp();
delay(100);

radio.setAutoAck(false);
delay(10);

radio.setRetries(5, 5);
delay(10);

radio.setPALevel(RF24_PA_LOW);
delay(10);

radio.setDataRate(RF24_250KBPS);
delay(10);

radio.setChannel(76);
delay(10);

radio.setCRCLength(RF24_CRC_16);
delay(10);

radio.openWritingPipe(direccion);
delay(10);

radio.stopListening();
delay(10);

radio.flush_tx();
radio.flush_rx();

Serial.println(“✓ Configuración completada”);
}

// Función para reiniciar el NRF24L01
void reiniciarNRF24() {
radio.powerDown();
delay(100);

if (radio.begin()) {
configurarNRF24();
Serial.println(“✓ NRF24 reiniciado”);
} else {
Serial.println(“✗ Error al reiniciar NRF24”);
nrfConectado = false;
}
}

// Función para verificar el sistema
void verificarSistema() {
if (nrfConectado) {
if (radio.getChannel() != 76) {
Serial.println(”\n⚠ Reiniciando configuración…”);
reiniciarNRF24();
}
}
}

// Función para mostrar estadísticas
void mostrarEstadisticas() {
Serial.println(”\n— ESTADÍSTICAS —”);
Serial.print(“Lecturas: “);
Serial.print(contadorLecturas);
Serial.print(” | Envíos: “);
Serial.println(contadorEnvios);
Serial.print(“Nivel actual: “);
Serial.print(datos.porcentajeLleno);
Serial.print(”% (”);
Serial.print(getNombreEstado(datos.nivelAgua));
Serial.println(”)”);
Serial.print(“Valor sensor: “);
Serial.println(datos.valorSensor);
Serial.println(”===================\n”);
}

// Función para mostrar el estado del sistema
void mostrarEstado() {
Serial.println(”\nNRF24L01: “ + String(nrfConectado ? “✓ OK” : “✗ FALLO”));
Serial.println(“Sensor:   Pin A0 (Analógico)”);
Serial.println(”\nSistema:  “ + String(nrfConectado ? “✓ LISTO” : “✗ NO LISTO”));
}
