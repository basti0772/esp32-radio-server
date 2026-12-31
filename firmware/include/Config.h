#pragma once

// Feste, nicht geheime Konfiguration des ESP32 Radio Servers (Etappen 3a/3b).
// WLAN-Zugangsdaten stehen NICHT hier, sondern in der lokalen, nicht
// committeten Datei Secrets.h (Vorlage: Secrets.example.h).
#include <cstddef>
#include <cstdint>
#include "RadioBrowserClient.h"

namespace config {

// Anzeige-/Discovery-Name des Servers (Wunsch aus Etappe 3a).
#if defined(CONFIG_IDF_TARGET_ESP32S2)
constexpr const char* kServerName = "ESP32-S2 Radio Server";
constexpr const char* kHostname = "esp-radio-server-s2";
#else
constexpr const char* kServerName = "ESP32 Radio Server";
constexpr const char* kHostname = "esp-radio-server";
#endif

// Servernamen-/Versionskompatibilitaet zum Squeezebox Radio 7.7.3:
// LMS meldet dafuer eine Fake-Version (*bestaetigt*, docs/PROTOCOL.md §12).
constexpr const char* kRadioCompatibleVersion = "7.999.999";

// Eigene Firmwareversion des ESP32-Servers (nur fuer Log/HTTP-Info).
constexpr const char* kFirmwareVersion = "0.17.1-stage04t";
// Treffer je Seite, Startoffset, Verbindungs- und Lesezeit in ms.
constexpr rb::Options kRadioBrowser{10, 0, 4500, 6000};

// --- Zentrale Sender-Konfiguration (Etappe 3b, EINZIGE Stelle) ---
// Die Laufzeit-Aenderung erfolgt ueber SCPI (PLAY:URL);
// diese Konstanten sind nur der Startwert nach jedem Boot.
// Default-Sender: SomaFM Groove Salad HTTP-MP3, 128 kbit/s (in Versuch 5
// als Direktstream mit LMS nachgewiesen, docs/TESTED_RADIO_STATIONS.md).
constexpr const char* kDefaultStationName = "SomaFM Groove Salad";
constexpr const char* kDefaultStationUrl =
    "http://ice1.somafm.com/groovesalad-128-mp3";
constexpr char kDefaultStationFormat = 'm';  // 'm' = MP3, 'a' = AAC-ADTS
constexpr uint8_t kDefaultStationBitrateKbps = 128;

// User-Agent im vom Radio zu sendenden HTTP-Request (Messform aus LMS,
// Versuch 5; SomaFM verlangt diese Legacy-UA, docs/DIRECT_STREAMING.md §6).
constexpr const char* kStreamUserAgent =
    "iTunes/4.7.1 (Windows; N; Windows 11 (64-bit); 8664; DE; cp1252) "
    "SqueezeCenter, Squeezebox Server, ESP32 Radio Server/0.4.0-stage03d";

// RESP-Timeout nach 'strm s' (ms): gemessen < 1,2 s inkl. Stationsantwort
// (SLIMPROTO_PLAYBACK_SEQUENCE §4); 10 s ist Reserve fuer DNS/Station.
constexpr uint32_t kRespTimeoutMs = 10000;
// Max. Redirect-Folgeversuche (3xx + Location) je Start (3d.1: 5).
constexpr uint32_t kMaxStreamRedirects = 5;
// Etappe 3d.2: TCP-Port des internen Streaming-Proxys (nur fuer das
// eine konfigurierte Radio/den aktiven Sender; kein offener Proxy).
constexpr uint16_t kProxyPort = 9001;
#ifndef ENABLE_WEB_FRONTEND
#define ENABLE_WEB_FRONTEND 0
#endif
#ifndef PROXY_BUFFER_KIB
#define PROXY_BUFFER_KIB 16
#endif
static_assert(PROXY_BUFFER_KIB == 4 || PROXY_BUFFER_KIB == 8 ||
              PROXY_BUFFER_KIB == 16 || PROXY_BUFFER_KIB == 32 ||
              PROXY_BUFFER_KIB == 48 || PROXY_BUFFER_KIB == 64,
              "Unsupported proxy buffer size");
constexpr uint32_t kProxyBufferBytes = PROXY_BUFFER_KIB * 1024u;
// Upstream-/Header-Timeout des Proxys/Resolvers (ms).
constexpr uint32_t kUpstreamTimeoutMs = 10000;
// Socket-Timeout in der Streaming-Phase des Proxys (ms): available()/
// read() duerfen die Hauptschleife nicht bis zum 10-s-Upstream-Timeout
// blockieren (H10-Befund D-052: 10,2 s Blockade bei Upstream-Pause ->
// Radio-Zeitueberschreitung schloss die Proxy-Verbindung). Gilt erst
// nach erfolgreichem Connect/Handshake bzw. ab Kopfempfang; Connect-
// und Header-Phase behalten kUpstreamTimeoutMs.
constexpr uint32_t kStreamSocketTimeoutMs = 100;
// SCPI-Eingabezeile: begrenzte Laenge (Zeichen inkl. NUL-Puffer in main.cpp).
constexpr size_t kScpiLineCap = 256;

constexpr uint16_t kDiscoveryPort = 3483;   // UDP, Antwort auf 'e'
constexpr uint16_t kSlimProtoPort = 3483;   // TCP, SlimProto
constexpr uint16_t kHttpPort = 9000;        // TCP, HTTP/CometD/JSON-RPC

constexpr unsigned long kSerialBaud = 115200;

// Log-Level: 0=Error, 1=Warn, 2=Info, 3=Debug (siehe Logger.h).
constexpr uint8_t kDefaultLogLevel = 2;

// Wiederverbindungsintervall des WLANs im Fehlerfall (Millisekunden).
// Bewusst lang: Ein laufender Verbindungsaufbau (Scanning/Auth/DHCP)
// bekommt 45 s ungestörte Zeit, bevor ein neuer Versuch gestartet wird.
// (Hardwaretest 3a: 20 s war zu kurz – Assoziation stand, IP kam nicht.)
constexpr uint32_t kWifiRetryMs = 45000;

// SlimProto-Keepalive-Intervall (Millisekunden): Wie LMS
// (Slimproto.pm/check_all_clients, $check_all_clients_time = 5 s) sendet
// der Server alle 5 s proaktiv 'strm t' (requestStatus). Hardwaretest 3a:
// Nur die Antwort auf 'STMt' genuegt nicht – ohne proactives 'strm t'
// sendet das Radio kein 'STMt' und trennt nach ~30 s (Deadlock).
constexpr uint32_t kSlimProtoKeepaliveMs = 5000;

// CometD-Streaming: serverstatus-Aktualisierung ueber die offene
// /meta/connect-Verbindung. Das Radio abonniert mit "subscribe:60"
// (Versuch 3 gemessen); LMS pusht die serverstatus-Daten entsprechend
// alle 60 s ueber die Streaming-Verbindung. Ohne diese Pushes (und ohne
// die dauerhaft offene Verbindung) verwirft SqueezePlay die Sitzung –
// Hardwaretest 3a: Fehlermeldung am Radio + SlimProto-Reconnect-Zyklen.
constexpr uint32_t kCometdStreamingRefreshMs = 60000;

// Leerlauf-Timeout des HTTP-Anfrage-Slots (Millisekunden). Gilt NICHT
// fuer die Streaming-Verbindung (die bleibt wie bei LMS offen).
constexpr uint32_t kHttpRequestIdleTimeoutMs = 3000;

}  // namespace config
