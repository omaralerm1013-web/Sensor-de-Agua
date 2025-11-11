//Receptor

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>

// Pines del NRF24L01
#define CE_PIN 9
#define CSN_PIN 10

// LED indicador de alerta
#define LED_ALERTA 3

// LEDs de nivel de agua
#define LED_ROJO 0
#define LED_AMARILLO 1
#define LED_VERDE 2

// Dirección del canal
byte direccion[5] = {'c','a','n','a','l'};

// Objeto radio
RF24 radio(CE_PIN, CSN_PIN);

// Estructura de datos recibidos
struct DatosRecibir {
  int valorSensor;
  float porcentajeLleno;
  int nivelAgua; // 0=vacío, 1=bajo, 2=medio, 3=alto
  bool alertaNivelBajo;
  String estado;
} datos;

// Variables de control
bool nrfConectado = false;
unsigned long ultimaRecepcion = 0;
unsigned long tiempoSinSenal = 0;
const unsigned long timeoutSenal = 2000;

void setup() {
  pinMode(LED_ALERTA, OUTPUT);
  pinMode(LED_ROJO, OUTPUT);
  pinMode(LED_AMARILLO, OUTPUT);
  pinMode(LED_VERDE, OUTPUT);
  
  Serial.begin(9600);
  Serial.println("===============================================");
  Serial.println("     MONITOR DE NIVEL DE AGUA - TINACO");
  Serial.println("===============================================");
  
  verificarNRF24();
  
  if (nrfConectado) {
    configurarNRF24();
  }
  
  Serial.println("\n--- ESTADO INICIAL ---");
  mostrarEstado();
  Serial.println("======================\n");
  
  digitalWrite(LED_ALERTA, LOW);
  digitalWrite(LED_ROJO, LOW);
  digitalWrite(LED_AMARILLO, LOW);
  digitalWrite(LED_VERDE, LOW);
  
  if (nrfConectado) {
    Serial.println("✓ Esperando datos del sensor...\n");
    Serial.println("┌───────────────────────────────────────────────┐");
    Serial.println("│  VALOR  │  NIVEL  │  ESTADO  │  ALERTA        │");
    Serial.println("├───────────────────────────────────────────────┤");
  }
}

void loop() {
  if (!nrfConectado) {
    digitalWrite(LED_ALERTA, LOW);
    Serial.println("✗ NRF24L01 no conectado");
    delay(500);
    return;
  }
  
  if (radio.available()) {
    radio.read(&datos, sizeof(datos));
    radio.flush_rx();
    
    ultimaRecepcion = millis();
    tiempoSinSenal = 0;
    
    // Control del LED de alerta
    if (datos.alertaNivelBajo) {
      digitalWrite(LED_ALERTA, !digitalRead(LED_ALERTA));
    } else {
      digitalWrite(LED_ALERTA, LOW);
    }
    
    // Actualizar LEDs según el nivel
    actualizarLedsNivel(datos.nivelAgua);
    
    mostrarDatos();
    
  } else {
    tiempoSinSenal = millis() - ultimaRecepcion;
    
    if (tiempoSinSenal > timeoutSenal && ultimaRecepcion > 0) {
      digitalWrite(LED_ALERTA, HIGH);
      
      static unsigned long ultimaAdvertencia = 0;
      if (millis() - ultimaAdvertencia > 3000) {
        ultimaAdvertencia = millis();
        Serial.println("└───────────────────────────────────────────────┘");
        Serial.print("\n⚠ PÉRDIDA DE SEÑAL (");
        Serial.print(tiempoSinSenal / 1000.0, 1);
        Serial.println(" seg)\n");
        Serial.println("┌───────────────────────────────────────────────┐");
        Serial.println("│  VALOR  │  NIVEL  │  ESTADO  │  ALERTA        │");
        Serial.println("├───────────────────────────────────────────────┤");
      }
    }
  }
  
  delay(10);
}

void mostrarDatos() {
  Serial.print("│  ");
  
  // Valor sensor (6 caracteres)
  if (datos.valorSensor < 1000) Serial.print(" ");
  if (datos.valorSensor < 100) Serial.print(" ");
  if (datos.valorSensor < 10) Serial.print(" ");
  Serial.print(datos.valorSensor);
  Serial.print("  │  ");
  
  // Porcentaje (6 caracteres)
  if (datos.porcentajeLleno < 100) Serial.print(" ");
  if (datos.porcentajeLleno < 10) Serial.print(" ");
  Serial.print((int)datos.porcentajeLleno);
  Serial.print("%  │  ");
  
  // Estado (7 caracteres)
  Serial.print(getNombreEstado(datos.nivelAgua));
  Serial.print(" │  ");
  
  // Alerta (14 caracteres)
  if (datos.alertaNivelBajo) {
    Serial.print("⚠ RELLENAR  ");
  } else if (datos.porcentajeLleno > 80) {
    Serial.print("✓ ÓPTIMO    ");
  } else if (datos.porcentajeLleno > 50) {
    Serial.print("✓ BIEN      ");
  } else {
    Serial.print("⚡ MODERADO  ");
  }
  
  Serial.println(" │");
}

// Función para actualizar los LEDs del nivel
void actualizarLedsNivel(int nivel) {
  digitalWrite(LED_ROJO, LOW);
  digitalWrite(LED_AMARILLO, LOW);
  digitalWrite(LED_VERDE, LOW);
  
  switch (nivel) {
    case 0: // Vacío
      digitalWrite(LED_ROJO, HIGH);
      break;
    case 1: // Bajo
      digitalWrite(LED_AMARILLO, HIGH);
      break;
    case 2: // Medio
      digitalWrite(LED_VERDE, HIGH);
      break;
    case 3: // Alto
      digitalWrite(LED_VERDE, HIGH);
      break;
    default:
      break;
  }
}

String getNombreEstado(int nivel) {
  switch (nivel) {
    case 0: return "VACÍO ";
    case 1: return "BAJO  ";
    case 2: return "MEDIO ";
    case 3: return "ALTO  ";
    default: return "ERROR ";
  }
}

void verificarNRF24() {
  Serial.print("Verificando NRF24L01... ");
  delay(100);
  
  if (radio.begin()) {
    delay(50);
    radio.setChannel(76);
    delay(10);
    
    if (radio.getChannel() == 76) {
      Serial.println("✓ CONECTADO");
      nrfConectado = true;
    } else {
      Serial.println("✗ ERROR");
      nrfConectado = false;
    }
  } else {
    Serial.println("✗ NO DETECTADO");
    nrfConectado = false;
  }
}

void configurarNRF24() {
  Serial.println("\nConfigurando NRF24L01...");
  delay(50);
  
  radio.setPALevel(RF24_PA_LOW);
  delay(10);
  radio.setDataRate(RF24_250KBPS);
  delay(10);
  radio.setChannel(76);
  delay(10);
  radio.setAutoAck(false);
  radio.setRetries(5, 5);
  delay(10);
  radio.openReadingPipe(1, direccion);
  delay(10);
  radio.startListening();
  delay(50);
  
  Serial.println("✓ Configuración OK");
  Serial.println("  - LED Alerta: Pin 3");
  Serial.println("  - LED Rojo:   Pin 0");
  Serial.println("  - LED Amarillo: Pin 1");
  Serial.println("  - LED Verde:  Pin 2");
  
  radio.flush_rx();
}

void mostrarEstado() {
  Serial.println("\nNRF24L01:   " + String(nrfConectado ? "✓ OK" : "✗ FALLO"));
  Serial.println("LED Alerta: Pin 3");
  Serial.println("LED Rojo:   Pin 0");
  Serial.println("LED Amarillo: Pin 1");
  Serial.println("LED Verde:  Pin 2");
  Serial.println("\nSistema:    " + String(nrfConectado ? "✓ LISTO" : "✗ NO LISTO"));
}
