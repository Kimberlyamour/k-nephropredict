#include <WiFi.h>
#include <WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <time.h>
// Configuration WiFi
const char* ssid = "iPhone 14 plus de kim";
const char* password = "kimberly";

// Configuration NTP
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 0; // GMT+0 (Sénégal time)
const int daylightOffset_sec = 0;

// Authentification web
const char* http_username = "admin";
const char* http_password = "admin";

// Configuration du capteur DS18B20
#define ONE_WIRE_BUS 4
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// Variables capteurs
float temperature = 0.0;
float pressure = 300.0; // Valeur initiale simulée
unsigned long lastReadTime = 0;

// Variables du capteur de pression MPX2202GP (simplifié)
const int pinP1 = 34;  // Entrée analogique

// Variables simulation
struct SimulationState {
  bool active = false;
  String type = "none";
  float target_temp = 0.0;
  float target_pressure = 0.0;
  unsigned long start_time = 0;
  unsigned long duration = 10000; // 10 secondes par défaut
  float initial_temp = 0.0;
  float initial_pressure = 0.0;
};

SimulationState simulation;

// Variables pour la synchronisation périodique du temps
unsigned long lastTimeSync = 0;
const unsigned long timeSyncInterval = 3600000; // Synchroniser toutes les heures (3600000 ms = 1 heure)

// Configuration des seuils d'alertes
struct AlertThresholds {
  float temp_warning_min;
  float temp_warning_max;
  float temp_critical_min;
  float temp_critical_max;
  float pressure_warning_min;
  float pressure_warning_max;
  float pressure_critical_min;
  float pressure_critical_max;
};

AlertThresholds thresholds = {
  35.0,  // temp_warning_min
  38.0,  // temp_warning_max
  34.0,  // temp_critical_min
  39.0,  // temp_critical_max
  -19.0, // pressure_warning_min
  49.0,  // pressure_warning_max
  -13.3, // pressure_critical_min
  53.3   // pressure_critical_max
};

// Structure pour les alertes historiques
struct HistoricalAlert {
  String timestamp;
  String type;
  String parameter;
  float value;
  String severity;
  String possible_causes;
  String recommendations;
  String patient_impact;
  String threshold_info;
};

std::vector<HistoricalAlert> historicalAlerts;

// Structures de données
struct User {
  String id;
  String firstName;
  String lastName;
  String username;
  String role;
  String password;
};

struct Intervention {
  String date;
  String type;
  float pressure;
  float temperature;
  String details;
};

// Données stockées
std::vector<User> users;
std::vector<Intervention> interventions;

// Serveur web
WebServer server(80);

// Prototypes de fonctions
void handleRoot();
void handleLogin();
void handleLogout();
void handleData();
void readSensors();
void handleGetUsers();
void handleAddUser();
void handleDeleteUser();
void handleGetInterventions();
void handleAddIntervention();
void handleDeleteIntervention();
String generateId();
String getContentType(String filename);
bool handleFileRead(String path);
void checkForAnomalies(float temp, float pressure);
String getPossibleCauses(String parameter, float value, String severity);
String getRecommendations(String parameter, String severity);
void logHistoricalAlert(String type, String parameter, float value, String severity);
void handleSimulation();
void startSimulation(String type, float target_temp, float target_pressure);
void stopSimulation();
void applySimulationEffects();
void syncTimeWithNTP();

void readSensors() {
  // Lecture température réelle
  sensors.requestTemperatures();
  temperature = sensors.getTempCByIndex(0);

  // Lecture pression simplifiée inspirée du code exemple
  int valeur = analogRead(pinP1);
  float tension = (valeur * 3.3) / 4095.0;

  // Conversion linéaire de la tension vers la pression (-13.3 à 53 kPa)
  // 0V = -13.3 kPa, 3.3V = 53 kPa
  pressure = (tension / 3.3) * (53.3 - (-13.3)) + (-13.3);

  // Application des limites
  if(pressure > 53.3) pressure = 53.3;
  if(pressure < -13.3) pressure = -13.3;

  // Testez en soufflant dans le capteur
  if (tension > 0.5) {
    Serial.println("✅ PRESSION DETECTEE!");
  }

  // Appliquer les effets de simulation si active
  if (simulation.active) {
    applySimulationEffects();
  }

  Serial.print("Température: ");
  Serial.print(temperature, 1);
  Serial.print(" °C, Pression: ");
  Serial.print(pressure, 1);
  Serial.println(" kPa");

  // Debug information simplifiée
  Serial.print("Tension capteur: ");
  Serial.print(tension, 3);
  Serial.println(" V");

  // Vérifier les anomalies après chaque lecture
  checkForAnomalies(temperature, pressure);
}

void applySimulationEffects() {
  unsigned long elapsed = millis() - simulation.start_time;
  float progress = min(1.0f, (float)elapsed / simulation.duration);
  
  if (simulation.type == "temperature-spike") {
    // Augmentation progressive de la température jusqu'à la cible
    temperature = simulation.initial_temp + (simulation.target_temp - simulation.initial_temp) * progress;
    Serial.print("Simulation température: ");
    Serial.print(temperature);
    Serial.print(" °C (progression: ");
    Serial.print(progress * 100);
    Serial.println("%)");
  }
  else if (simulation.type == "pressure-spike") {
    // Augmentation progressive de la pression jusqu'à la cible
    pressure = simulation.initial_pressure + (simulation.target_pressure - simulation.initial_pressure) * progress;
    Serial.print("Simulation pression: ");
    Serial.print(pressure);
    Serial.print(" kPa (progression: ");
    Serial.print(progress * 100);
    Serial.println("%)");
  }
  else if (simulation.type == "temperature-drop") {
    // Diminution progressive de la température jusqu'à la cible
    temperature = simulation.initial_temp - (simulation.initial_temp - simulation.target_temp) * progress;
    Serial.print("Simulation température: ");
    Serial.print(temperature);
    Serial.print(" °C (progression: ");
    Serial.print(progress * 100);
    Serial.println("%)");
  }
  else if (simulation.type == "pressure-drop") {
    // Diminution progressive de la pression jusqu'à la cible
    pressure = simulation.initial_pressure - (simulation.initial_pressure - simulation.target_pressure) * progress;
    Serial.print("Simulation pression: ");
    Serial.print(pressure);
    Serial.print(" kPa (progression: ");
    Serial.print(progress * 100);
    Serial.println("%)");
  }
  else if (simulation.type == "sensor-failure") {
    // Simulation de défaillance capteur (valeurs aberrantes)
    temperature = random(-100, 100);
    pressure = random(-500, 1500);
    Serial.println("Simulation défaillance capteur activée");
  }
  
  // Ne pas arrêter automatiquement - la simulation continue jusqu'à l'arrêt manuel
  // Les valeurs restent aux valeurs cibles une fois atteintes
  if (progress >= 1.0) {
    // Maintenir les valeurs cibles sans arrêter la simulation
    if (simulation.type == "temperature-spike") {
      temperature = simulation.target_temp;
    }
    else if (simulation.type == "pressure-spike") {
      pressure = simulation.target_pressure;
    }
    else if (simulation.type == "temperature-drop") {
      temperature = simulation.target_temp;
    }
    else if (simulation.type == "pressure-drop") {
      pressure = simulation.target_pressure;
    }
  }
}

void startSimulation(String type, float target_temp, float target_pressure) {
  simulation.active = true;
  simulation.type = type;
  simulation.target_temp = target_temp;
  simulation.target_pressure = target_pressure;
  simulation.start_time = millis();
  simulation.initial_temp = temperature;
  simulation.initial_pressure = pressure;
  
  Serial.print("Début simulation: ");
  Serial.print(type);
  Serial.print(" - Température cible: ");
  Serial.print(target_temp);
  Serial.print(" °C, Pression cible: ");
  Serial.print(target_pressure);
  Serial.println(" kPa");
}

void stopSimulation() {
  simulation.active = false;
  simulation.type = "none";
  Serial.println("Simulation terminée");
}

void handleSimulation() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }

  DynamicJsonDocument doc(256);
  DeserializationError error = deserializeJson(doc, server.arg("plain"));
  
  if (error) {
    server.send(400, "text/plain", "Bad Request");
    return;
  }

  String anomaly_type = doc["anomaly"].as<String>();
  float sim_temp = doc.containsKey("temperature") ? doc["temperature"].as<float>() : 0.0;
  float sim_pressure = doc.containsKey("pressure") ? doc["pressure"].as<float>() : 0.0;

  // Définir les valeurs cibles selon le type d'anomalie
  if (anomaly_type == "temperature-spike") {
    startSimulation("temperature-spike", 40.0, pressure); // Pic à 40°C
  }
  else if (anomaly_type == "pressure-spike") {
    startSimulation("pressure-spike", temperature, 50.0); // Pic à 50 kPa (dans la limite 53.3)
  }
  else if (anomaly_type == "temperature-drop") {
    startSimulation("temperature-drop", 30.0, pressure); // Chute à 30°C
  }
  else if (anomaly_type == "pressure-drop") {
    startSimulation("pressure-drop", temperature, -12.0); // Chute à -12 kPa (dans la limite -13.3)
  }
  else if (anomaly_type == "sensor-failure") {
    startSimulation("sensor-failure", 0, 0); // Défaillance capteur
  }
  else if (anomaly_type == "none") {
    stopSimulation();
  }
  else if (anomaly_type == "custom") {
    startSimulation("custom", sim_temp, sim_pressure);
  }

  server.send(200, "application/json", "{\"status\":\"simulation_started\", \"type\":\"" + anomaly_type + "\"}");
}

void checkForAnomalies(float temp, float pressure) {
  String severity = "normal";
  String parameter = "";
  float value = 0.0;
  String alertType = "threshold";
  
  // Vérification température
  if (temp >= thresholds.temp_critical_max) {
    severity = "critical";
    parameter = "temperature";
    value = temp;
    alertType = "Alerte critique température en hausse";
  } else if (temp <= thresholds.temp_critical_min) {
    severity = "critical";
    parameter = "temperature";
    value = temp;
    alertType = "Alerte critique température en baisse";
  } else if (temp <= thresholds.temp_warning_min) {
    severity = "warning";
    parameter = "temperature";
    value = temp;
    alertType = "Alerte avertissement température en baisse";
  } else if (temp >= thresholds.temp_warning_max) {
    severity = "warning";
    parameter = "temperature";
    value = temp;
    alertType = "Alerte avertissement température en hausse";
  }
  
  // Vérification pression
  if (pressure >= thresholds.pressure_critical_max) {
    // Toujours détecter les alertes de pression, même s'il y a déjà une alerte de température
    if (severity == "normal" || parameter != "pressure") {
      severity = "critical";
      parameter = "pressure";
      value = pressure;
      alertType = "Alerte critique pression en hausse";
    }
  } else if (pressure <= thresholds.pressure_critical_min) {
    if (severity == "normal" || parameter != "pressure") {
      severity = "critical";
      parameter = "pressure";
      value = pressure;
      alertType = "Alerte critique pression en baisse";
    }
  } else if (pressure <= thresholds.pressure_warning_min) {
    if (severity == "normal" || parameter != "pressure") {
      severity = "warning";
      parameter = "pressure";
      value = pressure;
      alertType = "Alerte avertissement pression en baisse";
    }
  } else if (pressure >= thresholds.pressure_warning_max) {
    if (severity == "normal" || parameter != "pressure") {
      severity = "warning";
      parameter = "pressure";
      value = pressure;
      alertType = "Alerte avertissement pression en hausse";
    }
  }
  
  // Loguer l'alerte si une anomalie est détectée
  if (severity != "normal") {
    logHistoricalAlert(alertType, parameter, value, severity);
  }
}

String getPossibleCauses(String parameter, float value, String severity) {
  String causes = "";
  
  if (parameter == "temperature") {
    if (value >= thresholds.temp_critical_max) {
      causes = "Problème de résistance chauffante; Débit de dialysat faible (pompe de dialysat ralentie ou obstruction); Défaillance du thermostat; Capteur de température défectueux";
    } else if (value <= thresholds.temp_critical_min) {
      causes = "Résistance chauffante grillée; Eau osmosée trop froide - Problème d'arrivée d'eau ou température ambiante trop basse; Fuite d'eau chaude - Inspecter les connexions et joints du système de chauffage; Capteur de température défectueux";
    } else if (value > thresholds.temp_warning_max) {
      causes = "Problème de résistance chauffante; Débit de dialysat faible (pompe de dialysat ralentie ou obstruction); Défaillance du thermostat; Capteur de température défectueux";
    } else if (value < thresholds.temp_warning_min) {
      causes = "Résistance chauffante grillée; Eau osmosée trop froide - Problème d'arrivée d'eau ou température ambiante trop basse; Fuite d'eau chaude - Inspecter les connexions et joints du système de chauffage; Capteur de température défectueux";
    }
  } else if (parameter == "pressure") {
    if (value >= thresholds.pressure_critical_max) {
      causes = "Obstruction dans les conduites ou les filtres; Problème de régulation de la pompe boost (pression de refoulement trop élevée); Obstruction partielle en aval (filtre colmaté, membrane d'osmose inverse obstruée); Capteur de pression défectueux";
    } else if (value <= thresholds.pressure_critical_min) {
      causes = "Panne ou perte de puissance de la pompe boost; Fuite au niveau des connexions ou des joints; Sonde de pression défectueuse ou déconnectée; Vanne de régulation défectueuse";
    } else if (value > thresholds.pressure_warning_max) {
      causes = "Obstruction dans les conduites ou les filtres; Problème de régulation de la pompe boost (pression de refoulement trop élevée); Obstruction partielle en aval (filtre colmaté, membrane d'osmose inverse obstruée); Capteur de pression défectueux";
    } else if (value < thresholds.pressure_warning_min) {
      causes = "Panne ou perte de puissance de la pompe boost; Fuite au niveau des connexions ou des joints; Sonde de pression défectueuse ou déconnectée; Vanne de régulation défectueuse";
    }
  }
  
  return causes;
}

String getRecommendations(String parameter, String severity) {
  String recommendations = "";

  if (severity == "critical") {
    if (parameter == "temperature") {
      recommendations = "ARRÊT IMMÉDIAT DU SYSTÈME; Contacter le service technique urgent; Isoler le circuit concerné; Vérifier la résistance chauffante et le thermostat";
    } else if (parameter == "pressure") {
      recommendations = "ARRÊT IMMÉDIAT DU SYSTÈME; Contacter le service technique urgent; Isoler le circuit concerné; Vérifier la pompe boost et les filtres";
    } else {
      recommendations = "ARRÊT IMMÉDIAT DU SYSTÈME; Contacter le service technique urgent; Isoler le circuit concerné";
    }
  } else if (severity == "warning") {
    if (parameter == "temperature") {
      recommendations = "Vérifier la résistance chauffante; Contrôler le débit de dialysat; Inspecter le thermostat; Surveiller l'évolution pendant 15 minutes";
    } else if (parameter == "pressure") {
      recommendations = "Vérifier l'état des filtres; Contrôler la pompe boost; Inspecter les connexions pour fuites; Surveiller l'évolution pendant 10 minutes";
    }
  }

  return recommendations;
}

String getPatientImpact(String parameter, float value) {
  String impact = "";

  if (parameter == "temperature") {
    if (value >= thresholds.temp_critical_max) {
      impact = "Hémolyse : Destruction des globules rouges, risque d'arrêt cardiaque dû à l'hyperkaliémie; Hypotension artérielle sévère : Due à la vasodilatation des vaisseaux sanguins; Malaise avec nausées et vomissements : Sensation de chaleur intense et agitation";
    } else if (value <= thresholds.temp_critical_min) {
      impact = "Hypothermie : Baisse de la température corporelle centrale, pouvant causer des frissons et des troubles cardiaques; Hypertension artérielle : Due à la vasoconstriction des vaisseaux sanguins; Inconfort majeur : Frissons constants pouvant masquer les signes d'une infection";
    }
  } else if (parameter == "pressure") {
    if (value >= thresholds.pressure_critical_max) {
      impact = "Coagulation du circuit sanguin : Formation de caillots dans le dialyseur, rendant le traitement inefficace et pouvant entraîner la perte du circuit de sang; Surcharge volémique (trop de liquide) : Arrêt de l'élimination de l'eau (ultrafiltration), risquant de provoquer une hypertension ou un œdème pulmonaire; Risque de rupture de la membrane : Endommagement du dialyseur dans les cas extrêmes";
    } else if (value <= thresholds.pressure_critical_min) {
      impact = "Fuite de la membrane du dialyseur : Danger le plus grave, risquant de provoquer une infection généralisée (choc septique) ou une perte de sang; Inefficacité de la dialyse : Élimination insuffisante des toxines et de l'excès d'eau; Problème d'accès vasculaire : Indique souvent un débit sanguin insuffisant au niveau de la fistule ou du cathéter";
    }
  }

  return impact;
}

String getFormattedTimestamp() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo)) {
    char timeStr[64];
    strftime(timeStr, sizeof(timeStr), "%d/%m/%Y %H:%M:%S", &timeinfo);
    return String(timeStr);
  } else {
    // Fallback en cas d'échec de récupération du temps
    Serial.println("Échec de récupération du temps local, utilisation du temps système");
    unsigned long currentMillis = millis();
    unsigned long totalSeconds = currentMillis / 1000;
    unsigned long totalMinutes = totalSeconds / 60;
    unsigned long totalHours = totalMinutes / 60;
    
    unsigned int hours = totalHours % 24;
    unsigned int minutes = totalMinutes % 60;
    unsigned int seconds = totalSeconds % 60;
    
    String formattedHours = String(hours);
    String formattedMinutes = String(minutes);
    String formattedSeconds = String(seconds);
    
    if (formattedHours.length() == 1) formattedHours = "0" + formattedHours;
    if (formattedMinutes.length() == 1) formattedMinutes = "0" + formattedMinutes;
    if (formattedSeconds.length() == 1) formattedSeconds = "0" + formattedSeconds;
    
    return "23/08/2025 " + formattedHours + ":" + formattedMinutes + ":" + formattedSeconds;
  }
}

void logHistoricalAlert(String type, String parameter, float value, String severity) {
  HistoricalAlert alert;
  alert.timestamp = getFormattedTimestamp();

  // Indiquer si l'alerte provient d'une simulation
  if (simulation.active) {
    alert.type = "SIMULATION - " + type;
  } else {
    alert.type = type;
  }

  alert.parameter = parameter;
  alert.value = value;
  alert.severity = severity;
  alert.possible_causes = getPossibleCauses(parameter, value, severity);
  alert.recommendations = getRecommendations(parameter, severity);
  
  
  // Ajouter des informations spécifiques sur les seuils dépassés
  String threshold_info = "";
  if (parameter == "temperature") {
    if (value >= thresholds.temp_critical_max) {
      threshold_info = "Seuil critique supérieur dépassé (> " + String(thresholds.temp_critical_max, 1) + "°C)";
    } else if (value <= thresholds.temp_critical_min) {
      threshold_info = "Seuil critique inférieur dépassé (< " + String(thresholds.temp_critical_min, 1) + "°C)";
    } else if (value >= thresholds.temp_warning_max) {
      threshold_info = "Seuil d'avertissement supérieur dépassé (> " + String(thresholds.temp_warning_max, 1) + "°C)";
    } else if (value <= thresholds.temp_warning_min) {
      threshold_info = "Seuil d'avertissement inférieur dépassé (< " + String(thresholds.temp_warning_min, 1) + "°C)";
    }
  } else if (parameter == "pressure") {
    if (value >= thresholds.pressure_critical_max) {
      threshold_info = "Seuil critique supérieur dépassé (> " + String(thresholds.pressure_critical_max, 1) + "kPa)";
    } else if (value <= thresholds.pressure_critical_min) {
      threshold_info = "Seuil critique inférieur dépassé (< " + String(thresholds.pressure_critical_min, 1) + "kPa)";
    } else if (value >= thresholds.pressure_warning_max) {
      threshold_info = "Seuil d'avertissement supérieur dépassé (> " + String(thresholds.pressure_warning_max, 1) + "kPa)";
    } else if (value <= thresholds.pressure_warning_min) {
      threshold_info = "Seuil d'avertissement inférieur dépassé (< " + String(thresholds.pressure_warning_min, 1) + "kPa)";
    }
  }
  
  // Ajouter les informations de seuil au champ dédié
  alert.threshold_info = threshold_info;

  // Ajouter l'impact sur le patient
  alert.patient_impact = getPatientImpact(parameter, value);

  historicalAlerts.push_back(alert);
  
  // Garder seulement les 100 dernières alertes pour éviter la saturation mémoire
  if (historicalAlerts.size() > 100) {
    historicalAlerts.erase(historicalAlerts.begin());
  }
  
  Serial.print("ALERTE: ");
  if (simulation.active) {
    Serial.print("[SIMULATION] ");
  }
  // Replace "pressure" with "pression" in parameter display
  if (parameter == "pressure") {
    Serial.print("pression");
  } else {
    Serial.print(parameter);
  }
  Serial.print(" = ");
  Serial.print(value);
  Serial.print(" (");
  Serial.print(severity);
  Serial.println(")");
  Serial.print("Seuil dépassé: ");
  Serial.println(threshold_info);
  Serial.print("Causes possibles: ");
  Serial.println(alert.possible_causes);
  Serial.print("Recommandations: ");
  Serial.println(alert.recommendations);

  // Afficher l'impact sur le patient seulement pour les alertes critiques et les simulations
  if (severity == "critical" || simulation.active) {
    Serial.print("Impact sur le patient: ");
    Serial.println(alert.patient_impact);
  }

  // Envoyer l'alerte critique au dashboard en temps réel
  if (severity == "critical") {
    Serial.println("ENVOI DE L'ALERTE CRITIQUE AU DASHBOARD...");
  }
}

void handleLogin() {
  if (server.hasArg("username") && server.hasArg("password")) {
    String username = server.arg("username");
    String password = server.arg("password");
    
    // Vérifier les identifiants
    bool authenticated = false;
    for (const auto& user : users) {
      if (user.username == username && user.password == password) {
        authenticated = true;
        break;
      }
    }

    if (authenticated || (username == http_username && password == http_password)) {
      server.sendHeader("Location", "/");
      server.sendHeader("Cache-Control", "no-cache");
      server.send(302);
      return;
    }
  }

  String errorMsg = server.hasArg("error") ? 
    "<div class='error-message'>Identifiant ou mot de passe incorrect</div>" : "";

  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Connexion - Système de Surveillance Dialyse</title>
  <style>
    * {
      box-sizing: border-box;
      margin: 0;
      padding: 0;
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
    }
    body {
      background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
      display: flex;
      justify-content: center;
      align-items: center;
      min-height: 100vh;
      padding: 20px;
    }
    .login-container {
      background: rgba(255, 255, 255, 0.95);
      padding: 40px;
      border-radius: 20px;
      box-shadow: 0 15px 35px rgba(0, 0, 0, 0.1);
      width: 100%;
      max-width: 450px;
      text-align: center;
      backdrop-filter: blur(10px);
      border: 1px solid rgba(255, 255, 255, 0.2);
    }
    .kidney-logo {
      width: 120px;
      height: 120px;
      margin: 0 auto 20px;
      display: block;
      filter: drop-shadow(0 5px 15px rgba(102, 126, 234, 0.3));
    }
    .app-title {
      color: #2c3e50;
      margin-bottom: 10px;
      font-size: 28px;
      font-weight: 700;
      background: linear-gradient(135deg, #667eea, #764ba2);
      -webkit-background-clip: text;
      -webkit-text-fill-color: transparent;
      background-clip: text;
    }
    .app-subtitle {
      color: #7f8c8d;
      margin-bottom: 30px;
      font-size: 16px;
      font-weight: 400;
    }
    .login-form {
      display: flex;
      flex-direction: column;
      gap: 20px;
    }
    .form-group {
      text-align: left;
    }
    .form-group label {
      display: block;
      margin-bottom: 8px;
      color: #2c3e50;
      font-weight: 600;
      font-size: 14px;
      text-transform: uppercase;
      letter-spacing: 0.5px;
    }
    .form-group input {
      width: 100%;
      padding: 16px 20px;
      border: 2px solid #e8e8e8;
      border-radius: 12px;
      font-size: 16px;
      transition: all 0.3s ease;
      background: #f8f9fa;
    }
    .form-group input:focus {
      outline: none;
      border-color: #667eea;
      background: white;
      box-shadow: 0 0 0 3px rgba(102, 126, 234, 0.1);
      transform: translateY(-2px);
    }
    .login-btn {
      background: linear-gradient(135deg, #667eea, #764ba2);
      color: white;
      border: none;
      padding: 18px;
      border-radius: 12px;
      font-size: 18px;
      font-weight: 600;
      cursor: pointer;
      transition: all 0.3s ease;
      margin-top: 10px;
      box-shadow: 0 5px 15px rgba(102, 126, 234, 0.3);
    }
    .login-btn:hover {
      transform: translateY(-3px);
      box-shadow: 0 8px 25px rgba(102, 126, 234, 0.4);
    }
    .login-btn:active {
      transform: translateY(-1px);
    }
    .error-message {
      color: #e74c3c;
      margin-top: 20px;
      padding: 12px;
      background: rgba(231, 76, 60, 0.1);
      border-radius: 8px;
      border-left: 4px solid #e74c3c;
      font-size: 14px;
      font-weight: 500;
    }
    .medical-badge {
      margin-top: 30px;
      padding: 10px;
      background: linear-gradient(135deg, #f8f9fa, #e9ecef);
      border-radius: 10px;
      font-size: 12px;
      color: #6c757d;
      border: 1px solid #dee2e6;
    }
    @media (max-width: 480px) {
      .login-container {
        padding: 30px 20px;
        margin: 10px;
      }
      .kidney-logo {
        width: 100px;
        height: 100px;
      }
      .app-title {
        font-size: 24px;
      }
    }
  </style>
</head>
<body>
  <div class="login-container">
    <!-- Logo Rein SVG Réaliste -->
    <svg class="kidney-logo" viewBox="0 0 100 100" xmlns="http://www.w3.org/2000/svg">
      <defs>
        <linearGradient id="kidneyGradient" x1="0%" y1="0%" x2="100%" y2="100%">
          <stop offset="0%" stop-color="#8e44ad" />
          <stop offset="100%" stop-color="#3498db" />
        </linearGradient>
        <filter id="shadow" x="-20%" y="-20%" width="140%" height="140%">
          <feGaussianBlur in="SourceAlpha" stdDeviation="3" />
          <feOffset dx="2" dy="2" result="offsetblur"/>
          <feFlood flood-color="rgba(142, 68, 173, 0.3)"/>
          <feComposite in2="offsetblur" operator="in"/>
          <feMerge>
            <feMergeNode/>
            <feMergeNode in="SourceGraphic"/>
          </feMerge>
        </filter>
      </defs>
      <!-- Forme de rein plus réaliste -->
      <path d="M30,50 
               C25,40 20,35 25,25 
               C30,15 40,20 45,30 
               C50,40 55,45 60,50 
               C65,55 70,60 75,65 
               C80,70 75,75 70,75 
               C65,75 60,70 55,65 
               C50,60 45,55 40,50 
               C35,45 30,45 30,50Z" 
            fill="url(#kidneyGradient)" 
            stroke="#2c3e50" 
            stroke-width="1.5" 
            filter="url(#shadow)"
            style="transition: all 0.3s ease;" />
      <!-- Détails internes du rein -->
      <path d="M40,35 C45,40 50,45 55,50" 
            stroke="#2c3e50" 
            stroke-width="1" 
            fill="none" 
            stroke-linecap="round" />
      <path d="M35,45 C40,50 45,55 50,60" 
            stroke="#2c3e50" 
            stroke-width="1" 
            fill="none" 
            stroke-linecap="round" />
      <circle cx="45" cy="40" r="2" fill="#2c3e50" />
      <circle cx="50" cy="55" r="2" fill="#2c3e50" />
    </svg>

    <h1 class="app-title">Système de Surveillance Dialyse</h1>
    <p class="app-subtitle">Connectez-vous pour accéder au tableau de bord</p>
    
    <form class="login-form" id="login-form" action="/login" method="POST">
      <div class="form-group">
        <label for="username">Nom d'utilisateur</label>
        <input type="text" id="username" name="username" placeholder="Entrez votre nom d'utilisateur" required/>
      </div>
      
      <div class="form-group">
        <label for="password">Mot de passe</label>
        <input type="password" id="password" name="password" placeholder="Entrez votre mot de passe" required/>
      </div>
      
      <button type="submit" class="login-btn">
        <span>🔒 Se connecter</span>
      </button>
    </form>
    
    )rawliteral" + errorMsg + R"rawliteral(
    
    <div class="medical-badge">
      ⚕️ Système médical certifié - Surveillance en temps réel
    </div>
  </div>

  <script>
    // Animation douce pour les entrées
    document.addEventListener('DOMContentLoaded', function() {
      const inputs = document.querySelectorAll('input');
      inputs.forEach(input => {
        input.addEventListener('focus', function() {
          this.parentElement.style.transform = 'translateY(-2px)';
        });
        input.addEventListener('blur', function() {
          this.parentElement.style.transform = 'translateY(0)';
        });
      });
      
      // Animation du logo
      const logo = document.querySelector('.kidney-logo');
      logo.addEventListener('mouseenter', function() {
        this.style.transform = 'scale(1.05) rotate(2deg)';
      });
      logo.addEventListener('mouseleave', function() {
        this.style.transform = 'scale(1) rotate(0)';
      });
    });
  </script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleRoot() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  // Vérifier si le fichier existe
  if (handleFileRead("/dashboard.html")) {
    return;
  }

  // Si le fichier n'existe pas, envoyer la page par défaut
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Dashboard Dialyse</title>
  <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
  <style>
    :root {
      --sidebar-width: 250px;
      --primary-color: #3498db;
      --danger-color: #e74c3c;
      --warning-color: #f39c12;
      --success-color: #2ecc71;
    }
    body {
      font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
      margin: 0;
      padding: 0;
      background-color: #f5f7fa;
    }
    #main-container {
      display: flex;
      min-height: 100vh;
    }
    #sidebar {
      width: var(--sidebar-width);
      background-color: #2c3e50;
      color: white;
      padding-top: 20px;
    }
    #sidebar ul {
      list-style: none;
      padding: 0;
    }
    #sidebar li a {
      display: block;
      color: white;
      padding: 15px 20px;
      text-decoration: none;
      transition: background 0.3s;
    }
    #sidebar li a:hover, #sidebar li a.active {
      background-color: #34495e;
    }
    #sidebar li a i {
      margin-right: 10px;
      width: 20px;
      text-align: center;
    }
    #content-container {
      flex: 1;
      padding: 20px;
    }
    .hidden-section {
      display: none;
    }
    .active-section {
      display: block;
    }
    .sensor-values {
      display: flex;
      gap: 20px;
      margin-bottom: 30px;
    }
    .sensor-values > div {
      flex: 1;
      background: white;
      padding: 20px;
      border-radius: 8px;
      box-shadow: 0 2px 5px rgba(0,0,0,0.1);
    }
    .normal-range {
      color: #7f8c8d;
      font-size: 0.9em;
    }
    .chart-container {
      height: 300px;
      margin-bottom: 30px;
      background: white;
      padding: 20px;
      border-radius: 8px;
      box-shadow: 0 2px 5px rgba(0,0,0,0.1);
    }
    #risk-indicator {
      padding: 15px;
      border-radius: 5px;
      margin: 20px 0;
      font-weight: bold;
      text-align: center;
    }
    .risk-green {
      background-color: #d5f5e3;
      color: #27ae60;
    }
    .risk-orange {
      background-color: #fdebd0;
      color: #f39c12;
    }
    .risk-red {
      background-color: #fadbd8;
      color: #e74c3c;
    }

    #simulation-status {
      padding: 15px;
      border-radius: 5px;
      margin: 20px 0;
      font-weight: bold;
      text-align: center;
      transition: all 0.3s ease;
    }
    
    .simulation-off {
      background-color: #d5f5e3;
      color: #27ae60;
    }
    
    .simulation-on {
      background-color: #fdebd0;
      color: #f39c12;
      animation: pulseWarning 1.5s infinite;
    }
    #predictive-alerts {
      margin-top: 20px;
      font-weight: bold;
      color: #dc3545;
    }
    #trend-indicator {
      margin-top: 10px;
      font-style: italic;
      text-align: center;
    }
    #user-management {
      background-color: #ffffff;
      padding: 20px;
      border-radius: 8px;
      box-shadow: 0 0 15px rgba(0,0,0,0.1);
      margin-bottom: 30px;
    }
    #user-form {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
      gap: 15px;
      margin-bottom: 20px;
    }
    #user-form label {
      font-weight: bold;
    }
    #user-form input, #user-form select {
      padding: 8px;
      border: 1px solid #ccc;
      border-radius: 4px;
    }
    #user-form button {
      grid-column: span 2;
      padding: 12px;
      background-color: #28a745;
      border: none;
      color: white;
      font-weight: bold;
      border-radius: 4px;
      cursor: pointer;
      transition: background-color 0.3s ease;
    }
    #user-form button:hover {
      background-color: #1e7e34;
    }
    #cancel-edit-btn {
      background-color: #6c757d;
    }
    #cancel-edit-btn:hover {
      background-color: #565e64;
    }
    #user-table {
      width: 100%;
      border-collapse: collapse;
    }
    #user-table th, #user-table td {
      border: 1px solid #ddd;
      padding: 8px;
      text-align: center;
    }
    #user-table th {
      background-color: #007bff;
      color: white;
    }
    #intervention-tracking {
      background-color: #ffffff;
      padding: 20px;
      border-radius: 8px;
      box-shadow: 0 0 15px rgba(0,0,0,0.1);
      margin-bottom: 30px;
    }
    #intervention-form {
      display: grid;
      grid-template-columns: 1fr;
      gap: 15px;
      margin-bottom: 20px;
    }
    #intervention-form label {
      font-weight: bold;
    }
    #intervention-form select, #intervention-form textarea {
      padding: 8px;
      border: 1px solid #ccc;
      border-radius: 4px;
      width: 100%;
      box-sizing: border-box;
    }
    #intervention-form button {
      padding: 12px;
      background-color: #17a2b8;
      border: none;
      color: white;
      font-weight: bold;
      border-radius: 4px;
      cursor: pointer;
      transition: background-color 0.3s ease;
    }
    #intervention-form button:hover {
      background-color: #117a8b;
    }
    #intervention-table {
      width: 100%;
      border-collapse: collapse;
    }
    #intervention-table th, #intervention-table td {
      border: 1px solid #ddd;
      padding: 8px;
      text-align: center;
    }
    #intervention-table th {
      background-color: #17a2b8;
      color: white;
    }
    #fault-simulator {
      background-color: #ffffff;
      padding: 20px;
      border-radius: 8px;
      box-shadow: 0 0 15px rgba(0,0,0,0.1);
    }
    #simulator-form {
      display: grid;
      grid-template-columns: repeat(auto-fit, minmax(200px, 1fr));
      gap: 15px;
    }
    #simulator-form label {
      font-weight: bold;
      margin-bottom: 5px;
      display: block;
    }
    #simulator-form input, 
    #simulator-form select {
      padding: 8px;
      border: 1px solid #ccc;
      border-radius: 4px;
      width: 100%;
    }
    #simulator-form button {
      grid-column: span 2;
      padding: 12px;
      background-color: #ffc107;
      border: none;
      color: black;
      font-weight: bold;
      border-radius: 4px;
      cursor: pointer;
      transition: background-color 0.3s ease;
    }
    #simulator-form button:hover {
      background-color: #e0a800;
    }
    @keyframes pulseWarning {
      0% { box-shadow: 0 0 0 0 rgba(255, 193, 7, 0.7); }
      70% { box-shadow: 0 0 0 10px rgba(255, 193, 7, 0); }
      100% { box-shadow: 0 0 0 0 rgba(255, 193, 7, 0); }
    }
    .simulating {
      animation: pulseWarning 1.5s infinite;
    }
  </style>
</head>
<body>
  <div id="main-container">
    <nav id="sidebar">
      <ul>
        <li><a href="#" data-target="dashboard" class="active"><i class="fas fa-tachometer-alt"></i> Dashboard Technique</a></li>
        <li><a href="#" data-target="alert-history"><i class="fas fa-history"></i> Historique des Alertes</a></li>
        <li><a href="#" data-target="user-management"><i class="fas fa-users-cog"></i> Gestion des Utilisateurs</a></li>
        <li><a href="#" data-target="intervention-tracking"><i class="fas fa-clipboard-list"></i> Suivi des Interventions</a></li>
        <li><a href="#" data-target="fault-simulator"><i class="fas fa-bug"></i> Simulateur de Pannes</a></li>
      </ul>
    </nav>

    <div id="content-container">
      <section id="dashboard" class="active-section">
        <div style="display: flex; justify-content: space-between; align-items: center; margin-bottom: 20px;">
          <h1 style="margin: 0;">K-NEPHROPREDICT</h1>
          <button onclick="logout()" style="background: linear-gradient(135deg, #e74c3c, #c0392b); 
                    color: white; border: none; padding: 10px 20px; border-radius: 8px; 
                    cursor: pointer; font-weight: bold; transition: all 0.3s ease;">
            🚪 Déconnexion
          </button>
        </div>
        
        <div class="sensor-values">
          <div>
            <h3>Température du dialysat(DS18B20)</h3>
            <p id="temperature-value">-- °C</p>
            <p class="normal-range">Plage normale : 34 °C - 39 °C</p>
          </div>
          <div>
            <h3>Pression transmembranaire (MPX2202GP)</h3>
            <p id="pressure-value">-- kPa</p>
            <p class="normal-range">Plage normale : -13.3 kPa - 53.3 kPa</p>
          </div>
        </div>
        
        <div class="chart-container">
          <canvas id="temperatureChart"></canvas>
        </div>
        
        <div class="chart-container">
          <canvas id="pressureChart"></canvas>
        </div>
        
        <div id="risk-indicator" class="risk-green">Niveau de risque : FAIBLE</div>
        <div id="trend-indicator">Tendance : stable</div>
        <div id="simulation-status" class="simulation-off">Simulation : INACTIVE</div>
        <div id="predictive-alerts"></div>
      </section>

      <!-- Historique des alertes -->
      <section id="alert-history" class="hidden-section">
        <h2>Historique des Alertes</h2>
        <div style="margin-bottom: 20px;">
          <button onclick="loadAlertHistory()" style="background: linear-gradient(135deg, #3498db, #2980b9); 
                    color: white; border: none; padding: 10px 20px; border-radius: 8px; 
                    cursor: pointer; font-weight: bold; transition: all 0.3s ease;">
            🔄 Actualiser l'historique
          </button>
          <span id="alert-count" style="margin-left: 15px; color: #7f8c8d;"></span>
        </div>
        <div id="alert-history-container" style="max-height: 600px; overflow-y: auto;">
          <table id="alert-history-table" style="width: 100%; border-collapse: collapse;">
            <thead>
              <tr style="background-color: #2c3e50; color: white;">
                <th style="padding: 12px; text-align: left;">Date/Heure</th>
                <th style="padding: 12px; text-align: left;">Type</th>
                <th style="padding: 12px; text-align: left;">Paramètre</th>
                <th style="padding: 12px; text-align: left;">Valeur</th>
                <th style="padding: 12px; text-align: left;">Sévérité</th>
                <th style="padding: 12px; text-align: left;">Actions</th>
              </tr>
            </thead>
            <tbody id="alert-history-body">
              <!-- Les alertes seront chargées ici dynamiquement -->
            </tbody>
          </table>
        </div>
        <div id="alert-details-modal" style="display: none; position: fixed; top: 50%; left: 50%; transform: translate(-50%, -50%); 
              background: white; padding: 20px; border-radius: 10px; box-shadow: 0 5px 25px rgba(0,0,0,0.3); z-index: 1000; width: 80%; max-width: 600px;">
          <h3 id="modal-title">Détails de l'alerte</h3>
          <div id="modal-content"></div>
          <button onclick="closeAlertModal()" style="margin-top: 20px; padding: 10px 20px; background: #e74c3c; color: white; border: none; border-radius: 5px; cursor: pointer;">
            Fermer
          </button>
        </div>
        <div id="modal-overlay" style="display: none; position: fixed; top: 0; left: 0; width: 100%; height: 100%; background: rgba(0,0,0,0.5); z-index: 999;"></div>
      </section>

      <!-- Gestion des utilisateurs -->
      <section id="user-management" class="hidden-section">
        <h2>Gestion des Utilisateurs</h2>
        <form id="user-form">
          <input type="hidden" id="edit-user-id" />
          <label for="first-name">Prénom :</label>
          <input type="text" id="first-name" required />
          <label for="last-name">Nom :</label>
          <input type="text" id="last-name" required />
          <label for="username-user">Nom d'utilisateur :</label>
          <input type="text" id="username-user" required />
          <label for="role">Fonction :</label>
          <select id="role" required>
            <option value="ingenieur">Ingénieur biomédical</option>
            <option value="technicien">Technicien biomédical</option>
          </select>
          <label for="password-user">Mot de passe :</label>
          <input type="password" id="password-user" required />
          <button type="submit">Ajouter / Modifier</button>
          <button type="button" id="cancel-edit-btn" class="hidden">Annuler</button>
        </form>
        <table id="user-table">
          <thead>
            <tr>
              <th>Prénom</th>
              <th>Nom</th>
              <th>Nom d'utilisateur</th>
              <th>Fonction</th>
              <th>Actions</th>
            </tr>
          </thead>
          <tbody></tbody>
        </table>
      </section>

      <!-- Suivi des interventions -->
      <section id="intervention-tracking" class="hidden-section">
        <h2>Suivi des Interventions</h2>
        <form id="intervention-form">
          <input type="hidden" id="edit-intervention-index" value="" />
          <label for="intervention-type">Type d'intervention :</label>
          <select id="intervention-type" required>
            <option value="aucune-panne">Aucune panne</option>
            <option value="maintenance-preventive">Maintenance préventive</option>
            <option value="maintenance-curative-corrective">Maintenance curative/corrective</option>
          </select>
          <label for="intervention-pressure">Pression (kPa) :</label>
          <input type="number" id="intervention-pressure" step="0.01" />
          <label for="intervention-temperature">Température (°C) :</label>
          <input type="number" id="intervention-temperature" step="0.1" />
          <label for="intervention-details">Détails de l'intervention :</label>
          <textarea id="intervention-details" rows="4"></textarea>
          <button type="submit">Enregistrer l'intervention</button>
          <button type="button" id="cancel-edit-intervention-btn" class="hidden">Annuler</button>
        </form>
        <table id="intervention-table">
          <thead>
            <tr>
              <th>Date</th>
              <th>Type</th>
              <th>Pression (kPa)</th>
              <th>Température (°C)</th>
              <th>Détails</th>
              <th>Actions</th>
            </tr>
          </thead>
          <tbody></tbody>
        </table>
      </section>

      <!-- Simulateur de pannes -->
      <section id="fault-simulator" class="hidden-section">
        <h2>Simulateur de Pannes</h2>
        <form id="simulator-form">
          <label for="sim-pressure">Pression (kPa) :</label>
          <input type="number" id="sim-pressure" step="0.01" />
          <label for="sim-temperature">Température (°C) :</label>
          <input type="number" id="sim-temperature" step="0.1" />
          <label for="sim-anomaly">Injection d'anomalie :</label>
          <select id="sim-anomaly">
            <option value="none">Aucune</option>
            <option value="pressure-spike">Pic de pression</option>
            <option value="temperature-spike">Pic de température</option>
            <option value="pressure-drop">Chute de pression</option>
            <option value="temperature-drop">Chute de température</option>
            <option value="sensor-failure">Défaillance capteur</option>
          </select>
          <button type="submit">Simuler</button>
          <button type="button" id="stop-simulation-btn">Arrêter Simulation</button>
        </form>
      </section>
    </div>
  </div>

  <script>
    // Initialisation des graphiques
    const tempCtx = document.getElementById('temperatureChart').getContext('2d');
    const pressureCtx = document.getElementById('pressureChart').getContext('2d');
    
    const temperatureChart = new Chart(tempCtx, {
      type: 'line',
      data: {
        labels: [],
        datasets: [{
          label: 'Température (°C)',
          data: [],
          borderColor: 'rgb(231, 76, 60)',
          backgroundColor: 'rgba(231, 76, 60, 0.1)',
          borderWidth: 2,
          tension: 0.1,
          fill: true
        }]
      },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        animation: {
          duration: 0
        },
        scales: {
          y: {
            min: 30,
            max: 42,
            title: {
              display: true,
              text: 'Température (°C)'
            }
          },
          x: {
            title: {
              display: true,
              text: 'Temps'
            },
            grid: {
              display: false
            }
          }
        }
      }
    });
    
    const pressureChart = new Chart(pressureCtx, {
      type: 'line',
      data: {
        labels: [],
        datasets: [{
          label: 'Pression (kPa)',
          data: [],
          borderColor: 'rgb(52, 152, 219)',
          backgroundColor: 'rgba(52, 152, 219, 0.1)',
          borderWidth: 2,
          tension: 0.1,
          fill: true
        }]
      },
      options: {
        responsive: true,
        maintainAspectRatio: false,
        animation: {
          duration: 0
        },
        scales: {
          y: {
            min: -15,
            max: 55,
            title: {
              display: true,
              text: 'Pression (kPa)'
            }
          },
          x: {
            title: {
              display: true,
              text: 'Temps'
            },
            grid: {
              display: false
            }
          }
        }
      }
    });
    
    // Gestion des onglets
    document.querySelectorAll('#sidebar a').forEach(link => {
      link.addEventListener('click', function(e) {
        e.preventDefault();
        const target = this.getAttribute('data-target');
        
        document.querySelectorAll('#sidebar a').forEach(a => a.classList.remove('active'));
        this.classList.add('active');
        
        document.querySelectorAll('section').forEach(section => {
          section.classList.add('hidden-section');
          section.classList.remove('active-section');
        });
        document.getElementById(target).classList.remove('hidden-section');
        document.getElementById(target).classList.add('active-section');
      });
    });

    // Gestion formulaire utilisateurs
    document.getElementById('user-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        await ajouterOuModifierUtilisateur();
    });

    document.getElementById('cancel-edit-btn').addEventListener('click', annulerEditionUtilisateur);

    // Gestion formulaire interventions
    document.getElementById('intervention-form').addEventListener('submit', async (e) => {
        e.preventDefault();
        await enregistrerIntervention();
    });

    document.getElementById('cancel-edit-intervention-btn').addEventListener('click', annulerEditionIntervention);

    // Gestion simulateur de pannes
    document.getElementById('simulator-form').addEventListener('submit', (e) => {
        e.preventDefault();
        activerSimulation();
    });

    document.getElementById('stop-simulation-btn').addEventListener('click', arreterSimulation);

    // Fonctions pour la gestion des utilisateurs
    async function ajouterOuModifierUtilisateur() {
        const id = document.getElementById('edit-user-id').value;
        const firstName = document.getElementById('first-name').value;
        const lastName = document.getElementById('last-name').value;
        const username = document.getElementById('username-user').value;
        const role = document.getElementById('role').value;
        const password = document.getElementById('password-user').value;

        const userData = {
            id: id || Date.now().toString(),
            firstName,
            lastName,
            username,
            role,
            password
        };

        try {
            const response = await fetch('/api/users', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify(userData)
            });

            const result = await response.json();
            if (result.status === 'success') {
                chargerUtilisateurs();
                document.getElementById('user-form').reset();
                document.getElementById('edit-user-id').value = '';
                document.getElementById('cancel-edit-btn').classList.add('hidden');
            }
        } catch (error) {
            console.error('Erreur:', error);
        }
    }

    async function chargerUtilisateurs() {
        try {
            const response = await fetch('/api/users');
            const users = await response.json();
            
            const tbody = document.querySelector('#user-table tbody');
            tbody.innerHTML = '';
            
            users.forEach((user) => {
                const tr = document.createElement('tr');
                tr.innerHTML = `
                    <td>${user.firstName}</td>
                    <td>${user.lastName}</td>
                    <td>${user.username}</td>
                    <td>${user.role === 'ingenieur' ? 'Ingénieur biomédical' : 'Technicien biomédical'}</td>
                    <td>
                        <button onclick="editerUtilisateur('${user.id}')">Modifier</button>
                        <button onclick="supprimerUtilisateur('${user.id}')">Supprimer</button>
                    </td>
                `;
                tbody.appendChild(tr);
            });
        } catch (error) {
            console.error('Erreur:', error);
        }
    }

    async function editerUtilisateur(userId) {
        try {
            const response = await fetch('/api/users');
            const users = await response.json();
            
            const user = users.find(u => u.id === userId);
            if (user) {
                document.getElementById('edit-user-id').value = user.id;
                document.getElementById('first-name').value = user.firstName;
                document.getElementById('last-name').value = user.lastName;
                document.getElementById('username-user').value = user.username;
                document.getElementById('role').value = user.role;
                document.getElementById('password-user').value = user.password;
                document.getElementById('cancel-edit-btn').classList.remove('hidden');
                
                // Faire défiler jusqu'au formulaire
                document.getElementById('user-form').scrollIntoView();
            }
        } catch (error) {
            console.error('Erreur:', error);
        }
    }

    async function supprimerUtilisateur(userId) {
        if (confirm('Êtes-vous sûr de vouloir supprimer cet utilisateur ?')) {
            try {
                const response = await fetch(`/api/users?id=${userId}`, {
                    method: 'DELETE'
                });
                
                const result = await response.json();
                if (result.status === 'success') {
                    chargerUtilisateurs();
                }
            } catch (error) {
                console.error('Erreur:', error);
            }
        }
    }

    function annulerEditionUtilisateur() {
        document.getElementById('user-form').reset();
        document.getElementById('edit-user-id').value = '';
        document.getElementById('cancel-edit-btn').classList.add('hidden');
    }

    // Fonctions pour la gestion des interventions
    async function enregistrerIntervention() {
        const index = document.getElementById('edit-intervention-index').value;
        const type = document.getElementById('intervention-type').value;
        const pressure = parseFloat(document.getElementById('intervention-pressure').value);
        const temperature = parseFloat(document.getElementById('intervention-temperature').value);
        const details = document.getElementById('intervention-details').value;

        const interventionData = {
            date: new Date().toISOString(),
            type,
            pressure,
            temperature,
            details
        };

        try {
            const response = await fetch('/api/interventions', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify(interventionData)
            });

            const result = await response.json();
            if (result.status === 'success') {
                chargerInterventions();
                document.getElementById('intervention-form').reset();
                document.getElementById('edit-intervention-index').value = '';
                document.getElementById('cancel-edit-intervention-btn').classList.add('hidden');
            }
        } catch (error) {
            console.error('Erreur:', error);
        }
    }

    async function chargerInterventions() {
        try {
            const response = await fetch('/api/interventions');
            const interventions = await response.json();
            
            const tbody = document.querySelector('#intervention-table tbody');
            tbody.innerHTML = '';
            
            interventions.forEach((intervention, index) => {
                const tr = document.createElement('tr');
                tr.innerHTML = `
                    <td>${new Date(intervention.date).toLocaleString()}</td>
                    <td>${intervention.type}</td>
                    <td>${intervention.pressure.toFixed(1)}</td>
                    <td>${intervention.temperature.toFixed(1)}</td>
                    <td>${intervention.details}</td>
                    <td>
                        <button onclick="supprimerIntervention(${index})">Supprimer</button>
                    </td>
                `;
                tbody.appendChild(tr);
            });
        } catch (error) {
            console.error('Erreur:', error);
        }
    }

    async function supprimerIntervention(index) {
        if (confirm('Êtes-vous sûr de vouloir supprimer cette intervention ?')) {
            try {
                const response = await fetch(`/api/interventions?index=${index}`, {
                    method: 'DELETE'
                });
                
                const result = await response.json();
                if (result.status === 'success') {
                    chargerInterventions();
                }
            } catch (error) {
                console.error('Erreur:', error);
            }
        }
    }

    function annulerEditionIntervention() {
        document.getElementById('intervention-form').reset();
        document.getElementById('edit-intervention-index').value = '';
        document.getElementById('cancel-edit-intervention-btn').classList.add('hidden');
    }

    // Fonction pour le simulateur de pannes
    async function activerSimulation() {
        const pressure = parseFloat(document.getElementById('sim-pressure').value) || 0;
        const temperature = parseFloat(document.getElementById('sim-temperature').value) || 0;
        const anomaly = document.getElementById('sim-anomaly').value;

        const simulationData = {
            anomaly: anomaly,
            pressure: pressure,
            temperature: temperature
        };

        try {
            const response = await fetch('/api/simulation', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify(simulationData)
            });

            const result = await response.json();
            if (result.status === 'simulation_started') {
                console.log("Simulation démarrée:", result.type);
                
                // Animation de simulation
                const form = document.getElementById('simulator-form');
                form.classList.add('simulating');
                
                // Arrêt de l'animation après 15 secondes (durée de la simulation)
                setTimeout(() => {
                    form.classList.remove('simulating');
                }, 15000);
            }
        } catch (error) {
            console.error('Erreur lors du démarrage de la simulation:', error);
        }
    }

    // Fonction pour arrêter la simulation
    async function arreterSimulation() {
        try {
            const response = await fetch('/api/simulation', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify({ anomaly: "none" })
            });

            const result = await response.json();
            if (result.status === 'simulation_started') {
                console.log("Simulation arrêtée");
                
                // Arrêter l'animation de simulation
                const form = document.getElementById('simulator-form');
                form.classList.remove('simulating');
                
                // Réinitialiser les valeurs du formulaire
                document.getElementById('sim-pressure').value = '';
                document.getElementById('sim-temperature').value = '';
                document.getElementById('sim-anomaly').value = 'none';
            }
        } catch (error) {
            console.error('Erreur lors de l\'arrêt de la simulation:', error);
        }
    }

    // Mise à jour des données
    function updateData() {
      fetch("/data")
        .then(response => response.json())
        .then(data => {
          const now = new Date();
          const timeLabel = now.getHours() + ":" + now.getMinutes() + ":" + now.getSeconds();
          
          // Stocker les données courantes pour accès global
          window.currentData = data;
          
          // Mise à jour température
          document.getElementById('temperature-value').textContent = data.temperature.toFixed(1) + " °C";
          updateChart(temperatureChart, timeLabel, data.temperature);
          
          // Mise à jour pression
          document.getElementById('pressure-value').textContent = data.pressure.toFixed(1) + " kPa";
          updateChart(pressureChart, timeLabel, data.pressure);
          
          // Évaluation du risque
          updateRiskIndicator(data.temperature, data.pressure);

          // Mise à jour de l'indicateur de tendance
          updateTrendIndicator(data.temperature, data.pressure);

          // Mise à jour du statut de simulation
          updateSimulationStatus(data);

          // Alertes prédictives améliorées
          checkPredictiveAlerts(data.temperature, data.pressure, data.active_alerts);
        })
        .catch(error => {
          console.error('Erreur lors de la récupération des données:', error);
        });
    }
    
    function updateChart(chart, label, value) {
      if (chart.data.labels.length > 15) {
        chart.data.labels.shift();
        chart.data.datasets[0].data.shift();
      }
      
      chart.data.labels.push(label);
      chart.data.datasets[0].data.push(value);
      chart.update();
    }
    
    function updateRiskIndicator(temp, press) {
      const indicator = document.getElementById('risk-indicator');
      
      if (temp > 39 || temp < 34 || press > 50.0 || press < -12.0) {
        indicator.className = 'risk-red';
        indicator.textContent = 'Niveau de risque : ÉLEVÉ';
      } else if (temp > 38 || temp < 35 || press > 45.0 || press < -10.0) {
        indicator.className = 'risk-orange';
        indicator.textContent = 'Niveau de risque : MODÉRÉ';
      } else {
        indicator.className = 'risk-green';
        indicator.textContent = 'Niveau de risque : FAIBLE';
      }
    }

    function updateTrendIndicator(temp, press) {
      const trendIndicator = document.getElementById('trend-indicator');
      let trendText = "Tendance : ";
      
      if (tempTrendIsRising()) {
        trendText += "Température en hausse";
      } else if (tempTrendIsFalling()) {
        trendText += "Température en baisse";
      }
      
      if (pressTrendIsRising()) {
        if (trendText !== "Tendance : ") trendText += ", ";
        trendText += "Pression en hausse";
      } else if (pressTrendIsFalling()) {
        if (trendText !== "Tendance : ") trendText += ", ";
        trendText += "Pression en baisse";
      }
      
      if (trendText === "Tendance : ") {
        trendText += "stable";
      }
      
      trendIndicator.textContent = trendText;
    }

    // Mise à jour du statut de simulation avec indicateur amélioré
    function updateSimulationStatus(data) {
      const simStatus = document.getElementById('simulation-status');
      
      // Vérifier si une simulation est active en regardant l'animation du formulaire
      const form = document.getElementById('simulator-form');
      const isSimulating = form.classList.contains('simulating');
      
      if (isSimulating) {
        simStatus.className = 'simulation-on';
        
        // Déterminer le type de simulation basé sur les valeurs actuelles
        const anomalySelect = document.getElementById('sim-anomaly');
        const anomalyType = anomalySelect.value;
        let simType = '';
        let simIcon = '🧪';
        
        if (anomalyType === "temperature-spike") {
          simType = 'Pic de température';
          simIcon = '🌡️';
        }
        else if (anomalyType === "pressure-spike") {
          simType = 'Pic de pression';
          simIcon = '💨';
        }
        else if (anomalyType === "temperature-drop") {
          simType = 'Chute de température';
          simIcon = '❄️';
        }
        else if (anomalyType === "pressure-drop") {
          simType = 'Chute de pression';
          simIcon = '💧';
        }
        else if (anomalyType === "sensor-failure") {
          simType = 'Défaillance capteur';
          simIcon = '⚠️';
        }
        else {
          simType = 'Simulation active';
        }
        
        simStatus.innerHTML = `${simIcon} <strong>SIMULATION ACTIVE</strong> - ${simType}<br>
                              <small>Temp: ${data.temperature.toFixed(1)}°C | Pression: ${data.pressure.toFixed(1)}kPa</small>`;
      } else {
        simStatus.className = 'simulation-off';
        simStatus.innerHTML = '🧪 Simulation : INACTIVE';
      }
    }

    // Alertes prédictives améliorées avec support des simulations
    function checkPredictiveAlerts(temp, press) {
      const alertsDiv = document.getElementById('predictive-alerts');
      alertsDiv.innerHTML = '';

      // Vérifier les alertes actives du serveur
      if (window.currentData && window.currentData.active_alerts) {
        window.currentData.active_alerts.forEach(alert => {
          let alertClass = '';
          let icon = '⚠️';
          let simulationIndicator = '';
          
          // Déterminer la classe et l'icône en fonction de la sévérité
          if (alert.severity === 'critical') {
            alertClass = 'alert-critical';
            icon = '🚨';
          } else if (alert.severity === 'warning') {
            alertClass = 'alert-warning';
            icon = '⚠️';
          }
          
          // Ajouter un indicateur pour les alertes de simulation
          if (alert.is_simulation) {
            alertClass += ' alert-simulation';
            icon = '🧪'; // Icône de simulation
            simulationIndicator = '<div class="simulation-indicator">🧪 SIMULATION</div>';
          }
          
          const alertHtml = `
            <div class="predictive-alert ${alertClass}">
              <div class="alert-header">
                <span class="alert-icon">${icon}</span>
                <span class="alert-title">${alert.type.startsWith('SIMULATION - ') ? '🧪 ' : ''}Alerte ${alert.severity === 'critical' ? 'CRITIQUE' : 'AVERTISSEMENT'} - ${alert.type.replace('SIMULATION - ', '')}</span>
              </div>
              ${simulationIndicator}
              <div class="alert-details">
                <strong>Valeur:</strong> ${alert.value} ${alert.parameter === 'temperature' ? '°C' : 'kPa'}<br>
                <strong>Seuil dépassé:</strong> ${alert.threshold_info}
              </div>
              <div class="alert-causes">
                <strong>Causes possibles:</strong><br>
                ${alert.possible_causes.split(';').map(cause => `• ${cause.trim()}`).join('<br>')}
              </div>
              <div class="alert-recommendations">
                <strong>Recommandations:</strong><br>
                ${alert.recommendations.split(';').map(rec => `• ${rec.trim()}`).join('<br>')}
              </div>
              <div class="alert-patient-impact">
                <strong>Impact sur le patient:</strong><br>
                ${alert.patient_impact.split(';').map(impact => `• ${impact.trim()}`).join('<br>')}
              </div>
              <div class="alert-timestamp">
                Détecté à: ${new Date().toLocaleString()}
              </div>
            </div>
          `;
          
          alertsDiv.innerHTML += alertHtml;
        });
      }

      // Ajouter du CSS pour les alertes (y compris les alertes de simulation)
      if (!document.getElementById('alert-styles')) {
        const style = document.createElement('style');
        style.id = 'alert-styles';
        style.textContent = `
          .predictive-alert {
            border: 2px solid #ff6b6b;
            border-radius: 8px;
            padding: 15px;
            margin: 10px 0;
            background: linear-gradient(135deg, #fff5f5, #ffe6e6);
          }
          .alert-critical {
            border-color: #e74c3c;
            background: linear-gradient(135deg, #fee, #fdd);
          }
          .alert-warning {
            border-color: #f39c12;
            background: linear-gradient(135deg, #fef5e7, #fdebd0);
          }
          .alert-simulation {
            border-color: #3498db !important;
            background: linear-gradient(135deg, #e8f4fd, #d6eaf8) !important;
            border-style: dashed !important;
          }
          .alert-header {
            display: flex;
            align-items: center;
            margin-bottom: 10px;
            font-weight: bold;
            font-size: 1.1em;
          }
          .alert-icon {
            font-size: 1.5em;
            margin-right: 10px;
          }
          .simulation-indicator {
            background-color: #3498db;
            color: white;
            padding: 5px 10px;
            border-radius: 4px;
            font-weight: bold;
            margin-bottom: 10px;
            text-align: center;
            font-size: 0.9em;
          }
          .alert-details, .alert-causes, .alert-recommendations, .alert-patient-impact {
            margin: 8px 0;
            padding: 8px;
            background: rgba(255,255,255,0.7);
            border-radius: 4px;
          }
          .alert-timestamp {
            font-size: 0.9em;
            color: #7f8c8d;
            text-align: right;
            margin-top: 10px;
          }
        `;
        document.head.appendChild(style);
      }
    }

    // Fonctions de détection de tendance (simplifiées)
    function tempTrendIsRising() {
      const data = temperatureChart.data.datasets[0].data;
      if (data.length < 3) return false;
      return data[data.length-1] > data[data.length-2] && data[data.length-2] > data[data.length-3];
    }

    function tempTrendIsFalling() {
      const data = temperatureChart.data.datasets[0].data;
      if (data.length < 3) return false;
      return data[data.length-1] < data[data.length-2] && data[data.length-2] < data[data.length-3];
    }

    function pressTrendIsRising() {
      const data = pressureChart.data.datasets[0].data;
      if (data.length < 3) return false;
      return data[data.length-1] > data[data.length-2] && data[data.length-2] > data[data.length-3];
    }

    function pressTrendIsFalling() {
      const data = pressureChart.data.datasets[0].data;
      if (data.length < 3) return false;
      return data[data.length-1] < data[data.length-2] && data[data.length-2] < data[data.length-3];
    }
    
    // Charger les données au démarrage
    document.addEventListener('DOMContentLoaded', () => {
        chargerUtilisateurs();
        chargerInterventions();
    });

    // Fonction de déconnexion
    function logout() {
      if (confirm('Êtes-vous sûr de vouloir vous déconnecter ?')) {
        fetch('/logout', {
          method: 'GET'
        })
        .then(response => {
          if (response.redirected) {
            window.location.href = response.url;
          }
        })
        .catch(error => {
          console.error('Erreur lors de la déconnexion:', error);
        });
      }
    }

    // Mise à jour toutes les 2 secondes
    setInterval(updateData, 2000);
    updateData();

    // Fonctions pour l'historique des alertes
    async function loadAlertHistory() {
      try {
        const response = await fetch('/api/alerts');
        const alerts = await response.json();
        
        const tbody = document.getElementById('alert-history-body');
        tbody.innerHTML = '';
        
        // Mettre à jour le compteur
        document.getElementById('alert-count').textContent = `${alerts.length} alerte(s) enregistrée(s)`;
        
        // Trier les alertes par timestamp (les plus récentes en premier)
        alerts.sort((a, b) => b.timestamp - a.timestamp);
        
        alerts.forEach((alert, index) => {
          const tr = document.createElement('tr');
          tr.style.backgroundColor = alert.severity === 'critical' ? '#fadbd8' : 
                                   alert.severity === 'warning' ? '#fdebd0' : '#ffffff';
          
          // Utiliser directement le timestamp formaté
          const formattedDate = alert.timestamp;
          
          tr.innerHTML = `
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">${formattedDate}</td>
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">${alert.type}</td>
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">${alert.parameter === 'pressure' ? 'Pression' : 'Température'}</td>
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">${alert.value} ${alert.parameter === 'pressure' ? 'kPa' : '°C'}</td>
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">
              <span style="padding: 4px 8px; border-radius: 4px; color: white; 
                background-color: ${alert.severity === 'critical' ? '#e74c3c' : '#f39c12'}">
                ${alert.severity === 'critical' ? 'CRITIQUE' : 'AVERTISSEMENT'}
              </span>
            </td>
            <td style="padding: 10px; border-bottom: 1px solid #ddd;">
              <button onclick="showAlertDetails(${index})" style="padding: 5px 10px; background: #3498db; color: white; border: none; border-radius: 4px; cursor: pointer; margin-right: 5px;">
                📋 Détails
              </button>
              <button onclick="showAlertDetails(${index})" style="padding: 5px 10px; background: #27ae60; color: white; border: none; border-radius: 4px; cursor: pointer;">
                🔓 Ouvrir
              </button>
            </td>
          `;
          tbody.appendChild(tr);
        });
        
      } catch (error) {
        console.error('Erreur lors du chargement de l\'historique:', error);
        document.getElementById('alert-count').textContent = 'Erreur de chargement';
      }
    }

    function showAlertDetails(index) {
      console.log('Opening alert details for index:', index);

      // Check if modal elements exist
      const modal = document.getElementById('alert-details-modal');
      const overlay = document.getElementById('modal-overlay');

      if (!modal) {
        console.error('Modal element not found!');
        alert('Erreur: Élément modal introuvable. Rechargez la page.');
        return;
      }

      if (!overlay) {
        console.error('Overlay element not found!');
        alert('Erreur: Élément overlay introuvable. Rechargez la page.');
        return;
      }

      console.log('Modal elements found, proceeding...');

      fetch('/api/alerts')
        .then(response => {
          console.log('API response status:', response.status);
          if (!response.ok) {
            throw new Error('HTTP ' + response.status);
          }
          return response.json();
        })
        .then(alerts => {
          console.log('Received alerts:', alerts);
          console.log('Number of alerts:', alerts ? alerts.length : 'undefined');

          if (!alerts || !Array.isArray(alerts)) {
            console.error('Invalid alerts response:', alerts);
            alert('Réponse API invalide');
            return;
          }

          console.log('Requested index:', index);

          if (alerts.length > index && alerts[index]) {
            const alert = alerts[index];
            console.log('Alert data:', alert);

            // Ensure all required fields exist
            if (!alert.timestamp || !alert.type || !alert.parameter) {
              console.error('Alert missing required fields:', alert);
              alert('Données d\'alerte incomplètes');
              return;
            }

            document.getElementById('modal-title').textContent = `Détails de l'alerte - ${alert.timestamp}`;

            const modalContent = `
              <div style="margin-bottom: 15px;">
                <strong>Type:</strong> ${alert.type}<br>
                <strong>Paramètre:</strong> ${alert.parameter === 'pressure' ? 'Pression' : 'Température'}<br>
                <strong>Valeur:</strong> ${alert.value} ${alert.parameter === 'pressure' ? 'kPa' : '°C'}<br>
                <strong>Sévérité:</strong> <span style="color: ${alert.severity === 'critical' ? '#e74c3c' : '#f39c12'}">${alert.severity ? alert.severity.toUpperCase() : 'INCONNUE'}</span>
              </div>
              <div style="margin-bottom: 15px;">
                <strong>Causes possibles:</strong><br>
                <div style="background: #f8f9fa; padding: 10px; border-radius: 5px; margin-top: 5px;">
                  ${alert.possible_causes ? alert.possible_causes.split(';').map(cause => `• ${cause.trim()}`).join('<br>') : 'Non disponible'}
                </div>
              </div>
              <div style="margin-bottom: 15px;">
                <strong>Recommandations:</strong><br>
                <div style="background: #e8f4f8; padding: 10px; border-radius: 5px; margin-top: 5px;">
                  ${alert.recommendations ? alert.recommendations.split(';').map(rec => `• ${rec.trim()}`).join('<br>') : 'Non disponible'}
                </div>
              </div>
              <div style="margin-bottom: 15px;">
                <strong>Impact sur le patient:</strong><br>
                <div style="background: #f8f9fa; padding: 10px; border-radius: 5px; margin-top: 5px;">
                  ${alert.patient_impact ? alert.patient_impact.split(';').map(impact => `• ${impact.trim()}`).join('<br>') : 'Non disponible'}
                </div>
              </div>
              <div style="margin-bottom: 20px; text-align: center;">
                <button onclick="printAlertDetails('${alert.timestamp}', '${alert.type}', '${alert.parameter}', '${alert.value}', '${alert.severity}', '${(alert.possible_causes || '').replace(/'/g, "\\'")}', '${(alert.recommendations || '').replace(/'/g, "\\'")}', '${(alert.patient_impact || '').replace(/'/g, "\\'")}')" style="background: linear-gradient(135deg, #27ae60, #2ecc71); color: white; border: none; padding: 10px 20px; border-radius: 8px; cursor: pointer; font-weight: bold; margin-right: 10px;">
                  🖨️ Imprimer
                </button>
                <button onclick="emailAlertDetails('${alert.timestamp}', '${alert.type}', '${alert.parameter}', '${alert.value}', '${alert.severity}', '${(alert.possible_causes || '').replace(/'/g, "\\'")}', '${(alert.recommendations || '').replace(/'/g, "\\'")}', '${(alert.patient_impact || '').replace(/'/g, "\\'")}')" style="background: linear-gradient(135deg, #3498db, #2980b9); color: white; border: none; padding: 10px 20px; border-radius: 8px; cursor: pointer; font-weight: bold;">
                  📧 Envoyer par email
                </button>
              </div>
            `;

            document.getElementById('modal-content').innerHTML = modalContent;

            // Force display with high z-index and ensure visibility
            modal.style.display = 'block';
            modal.style.zIndex = '10000';
            modal.style.position = 'fixed';
            modal.style.top = '50%';
            modal.style.left = '50%';
            modal.style.transform = 'translate(-50%, -50%)';
            modal.style.background = 'white';
            modal.style.padding = '20px';
            modal.style.borderRadius = '10px';
            modal.style.boxShadow = '0 5px 25px rgba(0,0,0,0.5)';
            modal.style.width = '80%';
            modal.style.maxWidth = '600px';

            overlay.style.display = 'block';
            overlay.style.zIndex = '9999';
            overlay.style.position = 'fixed';
            overlay.style.top = '0';
            overlay.style.left = '0';
            overlay.style.width = '100%';
            overlay.style.height = '100%';
            overlay.style.background = 'rgba(0,0,0,0.7)';

            console.log('Modal opened successfully with forced styling');
          } else {
            console.error('Alert not found at index:', index, 'Total alerts:', alerts.length);
            alert('Alerte non trouvée à l\'index ' + index + '. Total d\'alertes: ' + alerts.length);
          }
        })
        .catch(error => {
          console.error('Erreur lors du chargement des détails de l\'alerte:', error);
          alert('Erreur lors du chargement des détails de l\'alerte: ' + error.message);
        });
    }

    function closeAlertModal() {
      document.getElementById('alert-details-modal').style.display = 'none';
      document.getElementById('modal-overlay').style.display = 'none';
    }

    function printAlertDetails(timestamp, type, parameter, value, severity, possible_causes, recommendations, patient_impact) {
      const printWindow = window.open('', '_blank');
      const paramName = parameter === 'pressure' ? 'Pression' : 'Température';
      const unit = parameter === 'pressure' ? 'kPa' : '°C';
      const severityText = severity === 'critical' ? 'CRITIQUE' : 'AVERTISSEMENT';

      const printContent = `
        <!DOCTYPE html>
        <html>
        <head>
          <title>Détails de l'alerte - ${timestamp}</title>
          <style>
            body { font-family: Arial, sans-serif; margin: 20px; }
            h1 { color: #2c3e50; border-bottom: 2px solid #3498db; padding-bottom: 10px; }
            .alert-info { background: #f8f9fa; padding: 15px; border-radius: 5px; margin: 10px 0; }
            .section { margin: 20px 0; }
            .section h3 { color: #2c3e50; margin-bottom: 10px; }
            .severity-critical { color: #e74c3c; font-weight: bold; }
            .severity-warning { color: #f39c12; font-weight: bold; }
            .causes, .recommendations, .impact { background: #f8f9fa; padding: 10px; border-radius: 5px; margin: 10px 0; }
            .timestamp { text-align: right; color: #7f8c8d; font-size: 0.9em; }
            @media print { body { margin: 0; } }
          </style>
        </head>
        <body>
          <h1>📋 Rapport d'alerte - Système de Dialyse</h1>
          <div class="timestamp">Généré le: ${new Date().toLocaleString()}</div>

          <div class="alert-info">
            <h2>Informations de l'alerte</h2>
            <p><strong>Type:</strong> ${type}</p>
            <p><strong>Paramètre:</strong> ${paramName}</p>
            <p><strong>Valeur mesurée:</strong> ${value} ${unit}</p>
            <p><strong>Sévérité:</strong> <span class="severity-${severity}">${severityText}</span></p>
            <p><strong>Date/Heure:</strong> ${timestamp}</p>
          </div>

          <div class="section">
            <h3>🔍 Causes possibles</h3>
            <div class="causes">
              ${possible_causes.split(';').map(cause => `• ${cause.trim()}`).join('<br>')}
            </div>
          </div>

          <div class="section">
            <h3>💡 Recommandations</h3>
            <div class="recommendations">
              ${recommendations.split(';').map(rec => `• ${rec.trim()}`).join('<br>')}
            </div>
          </div>

          <div class="section">
            <h3>🏥 Impact sur le patient</h3>
            <div class="impact">
              ${patient_impact.split(';').map(impact => `• ${impact.trim()}`).join('<br>')}
            </div>
          </div>

          <div style="margin-top: 30px; text-align: center; color: #7f8c8d; font-size: 0.8em;">
            Rapport généré automatiquement par K-NEPHROPREDICT
          </div>
        </body>
        </html>
      `;

      printWindow.document.write(printContent);
      printWindow.document.close();
      printWindow.print();
    }

    function emailAlertDetails(timestamp, type, parameter, value, severity, possible_causes, recommendations, patient_impact) {
      const paramName = parameter === 'pressure' ? 'Pression' : 'Température';
      const unit = parameter === 'pressure' ? 'kPa' : '°C';
      const severityText = severity === 'critical' ? 'CRITIQUE' : 'AVERTISSEMENT';

      const subject = encodeURIComponent(`Alerte ${severityText} - ${type} - ${timestamp}`);
      const body = encodeURIComponent(`Rapport d'alerte - Système de Dialyse K-NEPHROPREDICT

INFORMATIONS DE L'ALERTE:
- Type: ${type}
- Paramètre: ${paramName}
- Valeur mesurée: ${value} ${unit}
- Sévérité: ${severityText}
- Date/Heure: ${timestamp}

CAUSES POSSIBLES:
${possible_causes.split(';').map(cause => `- ${cause.trim()}`).join('\n')}

RECOMMANDATIONS:
${recommendations.split(';').map(rec => `- ${rec.trim()}`).join('\n')}

IMPACT SUR LE PATIENT:
${patient_impact.split(';').map(impact => `- ${impact.trim()}`).join('\n')}

---
Rapport généré automatiquement le ${new Date().toLocaleString()}`);

      const mailtoLink = `mailto:kimberlyombwiri45@gmail.com?subject=${subject}&body=${body}`;
      window.location.href = mailtoLink;
    }

    // Charger automatiquement l'historique quand on accède à l'onglet
    document.addEventListener('DOMContentLoaded', function() {
      const observer = new MutationObserver(function(mutations) {
        mutations.forEach(function(mutation) {
          if (mutation.type === 'attributes' && mutation.attributeName === 'class') {
            const historySection = document.getElementById('alert-history');
            if (historySection.classList.contains('active-section')) {
              loadAlertHistory();
            }
          }
        });
      });
      
      observer.observe(document.getElementById('alert-history'), {
        attributes: true,
        attributeFilter: ['class']
      });
    });
  </script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleLogout() {
  server.sendHeader("Location", "/login");
  server.sendHeader("Cache-Control", "no-cache");
  server.sendHeader("Set-Cookie", "ESPSESSIONID=0");
  server.send(301);
}

void handleData() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }
  
  // Vérifier s'il y a des alertes actives
  String activeAlerts = "[]";
  if (!historicalAlerts.empty()) {
    DynamicJsonDocument alertDoc(4096);
    JsonArray alertArray = alertDoc.to<JsonArray>();
    
    // Prendre les 5 dernières alertes
    int startIdx = max(0, (int)historicalAlerts.size() - 5);
    for (int i = startIdx; i < historicalAlerts.size(); i++) {
      JsonObject alertObj = alertArray.createNestedObject();
      alertObj["parameter"] = historicalAlerts[i].parameter;
      alertObj["value"] = historicalAlerts[i].value;
      alertObj["severity"] = historicalAlerts[i].severity;
      alertObj["possible_causes"] = historicalAlerts[i].possible_causes;
      alertObj["recommendations"] = historicalAlerts[i].recommendations;
      alertObj["patient_impact"] = historicalAlerts[i].patient_impact;
      alertObj["threshold_info"] = historicalAlerts[i].threshold_info;
      alertObj["timestamp"] = historicalAlerts[i].timestamp;
      alertObj["type"] = historicalAlerts[i].type;

      // Ajouter un indicateur pour les alertes de simulation
      if (historicalAlerts[i].type.startsWith("SIMULATION - ")) {
        alertObj["is_simulation"] = true;
      } else {
        alertObj["is_simulation"] = false;
      }
    }
    
    String alertOutput;
    serializeJson(alertDoc, alertOutput);
    activeAlerts = alertOutput;
  }
  
  String json = "{";
  json += "\"temperature\": " + String(temperature, 1);
  json += ", \"pressure\": " + String(pressure, 1);
  json += ", \"active_alerts\": " + activeAlerts;
  json += "}";
  
  server.send(200, "application/json", json);
}

String generateId() {
  return String(micros()) + String(random(1000));
}

// Gestion des utilisateurs - API
void handleGetUsers() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  DynamicJsonDocument doc(1024);
  JsonArray array = doc.to<JsonArray>();
  
  for (const auto& user : users) {
    JsonObject obj = array.createNestedObject();
    obj["id"] = user.id;
    obj["firstName"] = user.firstName;
    obj["lastName"] = user.lastName;
    obj["username"] = user.username;
    obj["role"] = user.role;
    // Ne pas envoyer le mot de passe pour des raisons de sécurité
  }

  String output;
  serializeJson(doc, output);
  server.send(200, "application/json", output);
}

void handleAddUser() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }

  DynamicJsonDocument doc(256);
  DeserializationError error = deserializeJson(doc, server.arg("plain"));
  
  if (error) {
    server.send(400, "text/plain", "Bad Request");
    return;
  }

  User newUser;
  newUser.id = doc.containsKey("id") ? doc["id"].as<String>() : generateId();
  newUser.firstName = doc["firstName"].as<String>();
  newUser.lastName = doc["lastName"].as<String>();
  newUser.username = doc["username"].as<String>();
  newUser.role = doc["role"].as<String>();
  newUser.password = doc["password"].as<String>();

  // Vérifier si c'est une mise à jour
  bool found = false;
  for (auto& user : users) {
    if (user.id == newUser.id) {
      user = newUser;
      found = true;
      break;
    }
  }

  if (!found) {
    users.push_back(newUser);
  }

  server.send(200, "application/json", "{\"status\":\"success\", \"id\":\"" + newUser.id + "\"}");
}

void handleDeleteUser() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  if (server.method() != HTTP_DELETE) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }

  String id = server.arg("id");
  users.erase(std::remove_if(users.begin(), users.end(), 
             [id](const User& user) { return user.id == id; }), users.end());

  server.send(200, "application/json", "{\"status\":\"success\"}");
}

// Gestion des interventions - API
void handleGetInterventions() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  DynamicJsonDocument doc(2048);
  JsonArray array = doc.to<JsonArray>();
  
  for (const auto& intervention : interventions) {
    JsonObject obj = array.createNestedObject();
    obj["date"] = intervention.date;
    obj["type"] = intervention.type;
    obj["pressure"] = intervention.pressure;
    obj["temperature"] = intervention.temperature;
    obj["details"] = intervention.details;
  }

  String output;
  serializeJson(doc, output);
  server.send(200, "application/json", output);
}

void handleAddIntervention() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  if (server.method() != HTTP_POST) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }

  DynamicJsonDocument doc(512);
  DeserializationError error = deserializeJson(doc, server.arg("plain"));
  
  if (error) {
    server.send(400, "text/plain", "Bad Request");
    return;
  }

  Intervention newIntervention;
  newIntervention.date = doc.containsKey("date") ? doc["date"].as<String>() : String(millis());
  newIntervention.type = doc["type"].as<String>();
  newIntervention.pressure = doc["pressure"].as<float>();
  newIntervention.temperature = doc["temperature"].as<float>();
  newIntervention.details = doc["details"].as<String>();

  interventions.push_back(newIntervention);

  server.send(200, "application/json", "{\"status\":\"success\"}");
}

void handleDeleteIntervention() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  if (server.method() != HTTP_DELETE) {
    server.send(405, "text/plain", "Method Not Allowed");
    return;
  }

  int index = server.arg("index").toInt();
  if (index >= 0 && index < interventions.size()) {
    interventions.erase(interventions.begin() + index);
    server.send(200, "application/json", "{\"status\":\"success\"}");
  } else {
    server.send(400, "application/json", "{\"status\":\"error\", \"message\":\"Invalid index\"}");
  }
}

void handleGetAlerts() {
  if (!server.authenticate(http_username, http_password)) {
    server.requestAuthentication();
    return;
  }

  DynamicJsonDocument doc(4096);
  JsonArray array = doc.to<JsonArray>();
  
  for (const auto& alert : historicalAlerts) {
    JsonObject obj = array.createNestedObject();
    obj["timestamp"] = alert.timestamp;
    obj["type"] = alert.type;
    obj["parameter"] = alert.parameter;
    obj["value"] = alert.value;
    obj["severity"] = alert.severity;
    obj["possible_causes"] = alert.possible_causes;
    obj["recommendations"] = alert.recommendations;
    obj["patient_impact"] = alert.patient_impact;
    obj["threshold_info"] = alert.threshold_info;
  }

  String output;
  serializeJson(doc, output);
  server.send(200, "application/json", output);
}

String getContentType(String filename) {
  if (filename.endsWith(".html")) return "text/html";
  else if (filename.endsWith(".css")) return "text/css";
  else if (filename.endsWith(".js")) return "application/javascript";
  else if (filename.endsWith(".ico")) return "image/x-icon";
  else if (filename.endsWith(".png")) return "image/png";
  else if (filename.endsWith(".jpg")) return "image/jpeg";
  else if (filename.endsWith(".gif")) return "image/gif";
  else if (filename.endsWith(".svg")) return "image/svg+xml";
  return "text/plain";
}

bool handleFileRead(String path) {
  if (path.endsWith("/")) path += "index.html";
  String contentType = getContentType(path);
  
  if (SPIFFS.exists(path)) {
    File file = SPIFFS.open(path, "r");
    server.streamFile(file, contentType);
    file.close();
    return true;
  }
  return false;
}

void setup() {
  Serial.begin(115200);

  // Configuration du capteur de pression MPX2202GP (simplifié)
  pinMode(pinP1, INPUT);  // Entrée analogique

  // Initialisation capteur température
  sensors.begin();

  Serial.println("Capteur de pression initialisé (mode simplifié)");
  Serial.println("Plage de mesure: -13.3 kPa à 53 kPa");
  
  // Connexion WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connecté");
  Serial.println("IP: " + WiFi.localIP().toString());

  // Configuration du temps NTP
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.println("Configuration NTP démarrée");
  
  // Attendre que le temps soit synchronisé
  Serial.print("Synchronisation du temps");
  int timeout = 0;
  while (time(nullptr) < 1000000000 && timeout < 30) {
    Serial.print(".");
    delay(1000);
    timeout++;
  }
  Serial.println();
  
  if (time(nullptr) > 1000000000) {
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      Serial.println("Temps synchronisé avec NTP");
      char timeStr[64];
      strftime(timeStr, sizeof(timeStr), "%d/%m/%Y %H:%M:%S", &timeinfo);
      Serial.print("Heure actuelle: ");
      Serial.println(timeStr);
    }
  } else {
    Serial.println("Échec de la synchronisation NTP");
  }

  // Ajouter un utilisateur admin par défaut si vide
  if (users.empty()) {
    User admin;
    admin.id = generateId();
    admin.firstName = "Admin";
    admin.lastName = "System";
    admin.username = http_username;
    admin.role = "ingenieur";
    admin.password = http_password;
    users.push_back(admin);
  }

  // Initialisation SPIFFS
  if (!SPIFFS.begin(true)) {
    Serial.println("Erreur d'initialisation SPIFFS");
  }

  // Routes
  server.on("/", HTTP_GET, []() {
    if (!server.authenticate(http_username, http_password)) {
      return server.requestAuthentication();
    }
    handleRoot();
  });
  
  server.on("/login", HTTP_GET, handleLogin);
  server.on("/login", HTTP_POST, []() {
    if (server.arg("username") == http_username && server.arg("password") == http_password) {
      server.sendHeader("Location", "/");
      server.sendHeader("Cache-Control", "no-cache");
      server.send(302);
    } else {
      server.sendHeader("Location", "/login?error=1");
      server.send(302);
    }
  });
  
  server.on("/logout", handleLogout);
  server.on("/data", handleData);
  
  // Nouvelles routes API
server.on("/api/users", HTTP_GET, handleGetUsers);
server.on("/api/users", HTTP_POST, handleAddUser);
server.on("/api/users", HTTP_DELETE, handleDeleteUser);
server.on("/api/interventions", HTTP_GET, handleGetInterventions);
server.on("/api/interventions", HTTP_POST, handleAddIntervention);
server.on("/api/interventions", HTTP_DELETE, handleDeleteIntervention);
server.on("/api/alerts", HTTP_GET, handleGetAlerts);
server.on("/api/simulation", HTTP_POST, handleSimulation);
  
  // Gestion des fichiers statiques
  server.onNotFound([]() {
    if (!server.authenticate(http_username, http_password)) {
      return server.requestAuthentication();
    }
    if (!handleFileRead(server.uri())) {
      server.send(404, "text/plain", "404: Not Found");
    }
  });
  
  server.begin();
  Serial.println("Serveur HTTP démarré");
}

void syncTimeWithNTP() {
  Serial.println("Synchronisation périodique du temps NTP...");
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  // Attendre que le temps soit synchronisé
  Serial.print("Synchronisation en cours");
  int timeout = 0;
  while (time(nullptr) < 1000000000 && timeout < 10) {
    Serial.print(".");
    delay(1000);
    timeout++;
  }
  Serial.println();
  
  if (time(nullptr) > 1000000000) {
    struct tm timeinfo;
    if (getLocalTime(&timeinfo)) {
      Serial.println("Temps resynchronisé avec NTP");
      char timeStr[64];
      strftime(timeStr, sizeof(timeStr), "%d/%m/%Y %H:%M:%S", &timeinfo);
      Serial.print("Nouvelle heure: ");
      Serial.println(timeStr);
    }
  } else {
    Serial.println("Échec de la resynchronisation NTP");
  }
}

void loop() {
  server.handleClient();
  
  // Lecture capteurs toutes les 2 secondes
  if (millis() - lastReadTime >= 2000) {
    readSensors();
    lastReadTime = millis();
  }
  
  // Synchronisation périodique du temps NTP
  if (millis() - lastTimeSync >= timeSyncInterval) {
    syncTimeWithNTP();
    lastTimeSync = millis();
  }
}
