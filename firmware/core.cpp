// Inti OTA + WiFi (jangan diubah)
#include <Arduino.h>
#define IOS_CORE
#include "monitor.h"
#ifdef ESP32
#include <WiFi.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WebServer.h>
#include <LittleFS.h>
typedef WebServer WebSrv;
typedef WiFiMulti MultiWifi;
#define httpUpd httpUpdate
#define MDNS_UPDATE()
#define FS_BEGIN() LittleFS.begin(true)
#else
#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <ESP8266mDNS.h>
#include <WiFiClientSecure.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266httpUpdate.h>
#include <ESP8266WebServer.h>
#include <LittleFS.h>
typedef ESP8266WebServer WebSrv;
typedef ESP8266WiFiMulti MultiWifi;
#define httpUpd ESPhttpUpdate
#define MDNS_UPDATE() MDNS.update()
#define FS_BEGIN() LittleFS.begin()
#endif
#include "config.h"

void userSetup();
void userLoop();

static WebSrv web;
static MultiWifi multi;
static unsigned long lastCheck = 0;

static String readList() {
  File f = LittleFS.open("/wifi", "r");
  if (!f) return "";
  String v = f.readString();
  f.close();
  return v;
}
static void writeList(const String &v) {
  File f = LittleFS.open("/wifi", "w");
  f.print(v);
  f.close();
}
// Satu baris per WiFi: nama<TAB>sandi. skip = nama yang dibuang
static String without(const String &skip) {
  String all = readList(), res;
  int a = 0;
  while (a < (int)all.length()) {
    int b = all.indexOf('\n', a);
    if (b < 0) b = all.length();
    String line = all.substring(a, b);
    if (line.length() && line.substring(0, line.indexOf('\t')) != skip) res += line + "\n";
    a = b + 1;
  }
  return res;
}
static String esc(String v) {
  v.replace("&", "&amp;");
  v.replace("<", "&lt;");
  v.replace("\"", "&quot;");
  return v;
}
static bool safeMode = false;
static int bootCount = 0;
static int readBoot() {
  File f = LittleFS.open("/boot", "r");
  if (!f) return 0;
  int n = f.readString().toInt();
  f.close();
  return n;
}
static void setBoot(int n) {
  File f = LittleFS.open("/boot", "w");
  f.print(n);
  f.close();
}
static bool authOk() {
  File f = LittleFS.open("/pw", "r");
  if (!f) return true;
  String p = f.readString();
  f.close();
  if (!p.length() || web.authenticate("admin", p.c_str())) return true;
  web.requestAuthentication();
  return false;
}
static const char STYLE[] PROGMEM = R"=(<meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><style>body{margin:0;min-height:100vh;font:17px -apple-system,sans-serif;color:#e8fbff;background:linear-gradient(160deg,#052e36,#0b1017 70%);padding:20px;box-sizing:border-box}.c{background:#ffffff12;border:1px solid #2fd5c844;border-radius:20px;padding:18px;margin:14px 0}h1{margin:6px 0;color:#2fd5c8}input,button,.b{font:inherit;box-sizing:border-box;width:100%;padding:14px;margin:6px 0;border-radius:12px;border:0;background:#ffffff18;color:inherit;display:block;text-align:center;text-decoration:none}button,.b{background:linear-gradient(90deg,#ffb020,#ff7a18);color:#111;font-weight:700}.w{width:90px;height:90px;margin:20px auto;border-radius:50%;background:#2fd5c8;color:#052e36;font-size:52px;line-height:90px;text-align:center;animation:p .7s ease-out}@keyframes p{0%{transform:scale(0)}70%{transform:scale(1.2)}100%{transform:scale(1)}}</style>)=";

static void page() {
  if (!authOk()) return;
  String h = FPSTR(STYLE);
  h += F("<h1>&#128225; ArduinoIOS</h1><small>by FathirrX2Bot</small><div class=c><h3>Kirim WiFi ke ESP8266</h3><form method=post action=/save>Nama WiFi<input name=s id=s required>Sandi<input name=p id=p type=password><button>&#128640; KIRIM SEKARANG</button></form></div><div class=c><h3>Tersimpan di ESP</h3>");
  String all = readList();
  int a = 0;
  while (a < (int)all.length()) {
    int b = all.indexOf('\n', a);
    if (b < 0) b = all.length();
    String n = esc(all.substring(a, all.indexOf('\t', a)));
    h += "<form method=post action=/del><input type=hidden name=s value=\"" + n + "\"><button>Hapus " + n + "</button></form>";
    a = b + 1;
  }
  h += F("</div><form method=post action=/cek><button>&#11015; Cek update sekarang</button></form><form method=post action=/restart><button>&#128260; Restart ESP</button></form><script>var q=new URLSearchParams(location.hash.slice(1));if(q.get('s')){s.value=q.get('s');p.value=q.get('p')}</scr" "ipt>");
  h += String("<div class=c><h3>Status</h3>Versi: ") + FW_VERSION + "<br>Sinyal: " + WiFi.RSSI() + " dBm<br>Menyala: " + (millis() / 60000) + " menit</div>";
  if (safeMode) h += F("<div class=c><b>Mode penyelamat aktif.</b> Kodemu dijeda karena ESP sering restart. Upload kode yang sudah diperbaiki.</div>");
  h += F("<div class=c><h3>Sandi halaman ESP</h3><form method=post action=/pw>Sandi baru (kosong = tanpa sandi)<input name=p type=password><button>Simpan sandi</button></form></div>");
  h += F("<a class=b href=/bot>Bot Telegram</a><a class=b href=/panel>Panel kontrol</a><a class=b href=/serial>Serial Monitor</a>");
  web.send(200, "text/html", h);
}
static void done(const char *title, const char *info, bool restart) {
  String h = FPSTR(STYLE);
  h += "<div class=w>&#10003;</div><div class=c style='text-align:center'><h1>";
  h += title;
  h += "</h1><p>";
  h += info;
  h += "</p></div>";
  if (restart) h += F("<form method=post action=/restart><button>&#128260; Restart ESP sekarang</button></form>");
  h += F("<a class=b href=/>Kembali</a>");
  web.send(200, "text/html", h);
}
static void back() {
  web.sendHeader("Location", "/");
  web.send(303);
}
static void checkUpdate();
static String monLog, monRx;
ArduinoIOSMonitor IOSSerial;
size_t ArduinoIOSMonitor::write(uint8_t c) {
  if (monLog.length() > 2000) monLog.remove(0, 500);
  if (c) monLog += (char)c;
  return Serial.write(c);
}
int ArduinoIOSMonitor::available() { return monRx.length() ? monRx.length() : Serial.available(); }
int ArduinoIOSMonitor::peek() { return monRx.length() ? (uint8_t)monRx[0] : Serial.peek(); }
int ArduinoIOSMonitor::read() {
  if (!monRx.length()) return Serial.read();
  uint8_t c = monRx[0];
  monRx.remove(0, 1);
  return c;
}
static void monitorPage() {
  if (!authOk()) return;
  String h = FPSTR(STYLE);
  h += F("<h1>&#128421; Serial Monitor</h1><pre id=o style='background:#000;color:#6f6;padding:12px;border-radius:12px;height:55vh;overflow:auto;white-space:pre-wrap'></pre><form method=post action=/tx target=x><input name=t placeholder='Kirim ke ESP' autocomplete=off><button>Kirim</button></form><iframe name=x hidden></iframe><a class=b href=/>Pengaturan WiFi</a><script>setInterval(function(){fetch('/log').then(function(r){return r.text()}).then(function(t){if(o.textContent!=t){o.textContent=t;o.scrollTop=1e9}})},1000)</scr" "ipt>");
  web.send(200, "text/html", h);
}
static String panelRead() {
  File f = LittleFS.open("/panel", "r");
  if (!f) return "";
  String v = f.readString();
  f.close();
  return v;
}
static void panelWrite(const String &v) {
  File f = LittleFS.open("/panel", "w");
  f.print(v);
  f.close();
}
static bool pinOk(int p) {
#ifdef ESP32
  return p >= 0 && p <= 33 && !(p >= 6 && p <= 11);
#else
  return p >= 0 && p <= 16 && !(p >= 6 && p <= 11);
#endif
}
static void panelPage() {
  if (!authOk()) return;
  String h = FPSTR(STYLE);
  h += F("<h1>Panel kontrol</h1>");
  String all = panelRead();
  int a = 0;
  while (a < (int)all.length()) {
    int b = all.indexOf('\n', a);
    if (b < 0) b = all.length();
    int t = all.indexOf('\t', a);
    if (t > 0 && t < b) {
      String n = esc(all.substring(a, t)), g = all.substring(t + 1, b);
      h += "<div class=c><h3>" + n + " (GPIO " + g + ")</h3><button onclick=\"g(" + g + ",1)\">ON</button><button onclick=\"g(" + g + ",0)\">OFF</button><form method=post action=/pdel><input type=hidden name=g value=" + g + "><button>Hapus</button></form></div>";
    }
    a = b + 1;
  }
  h += F("<div class=c><h3>Tambah tombol</h3><form method=post action=/padd>Nama<input name=n required>Nomor GPIO<input name=g type=number required><button>Tambah</button></form></div><a class=b href=/>Kembali</a><script>function g(p,v){fetch('/gpio?p='+p+'&v='+v,{method:'POST'})}</scr" "ipt>");
  web.send(200, "text/html", h);
}
static void panelBack() {
  web.sendHeader("Location", "/panel");
  web.send(303);
}
static String botPart(int i) {
  File f = LittleFS.open("/bot", "r");
  if (!f) return "";
  String v = f.readString();
  f.close();
  int t = v.indexOf('\t');
  if (t < 0) return "";
  return i ? v.substring(t + 1) : v.substring(0, t);
}
// Dipakai kode bot. Token hanya tersimpan di ESP.
String aiosToken() { return botPart(0); }
String aiosChatId() { return botPart(1); }
static void botPage() {
  if (!authOk()) return;
  String h = FPSTR(STYLE);
  h += F("<h1>Bot Telegram</h1><div class=c><p>");
  h += aiosToken().length() ? F("Token sudah tersimpan.") : F("Token belum diisi.");
  h += F("</p><form method=post action=/botsave>Token dari @BotFather<input name=t type=password required>Chat ID kamu<input name=c value=\"");
  h += esc(aiosChatId());
  h += F("\"><button>Simpan lalu restart</button></form></div><a class=b href=/>Kembali</a>");
  web.send(200, "text/html", h);
}
static void routes() {
  web.on("/bot", botPage);
  web.on("/botsave", HTTP_POST, []() {
    if (!authOk()) return;
    String t = web.arg("t"), c = web.arg("c");
    t.trim();
    c.trim();
    File f = LittleFS.open("/bot", "w");
    f.print(t + "\t" + c);
    f.close();
    done("Bot disimpan", "ESP restart. Tunggu 30 detik.", false);
    delay(1000);
    ESP.restart();
  });
  web.on("/serial", monitorPage);
  web.on("/log", []() { if (!authOk()) return; web.send(200, "text/plain; charset=utf-8", monLog); });
  web.on("/tx", HTTP_POST, []() {
    if (!authOk()) return;
    if (monRx.length() < 500) monRx += web.arg("t") + "\n";
    web.send(204);
  });
  web.on("/", page);
  web.on("/panel", panelPage);
  web.on("/gpio", HTTP_POST, []() {
    if (!authOk()) return;
    int p = web.arg("p").toInt();
    if (!pinOk(p)) { web.send(400, "text/plain", "pin tidak boleh"); return; }
    pinMode(p, OUTPUT);
    digitalWrite(p, web.arg("v") == "1" ? HIGH : LOW);
    web.send(204);
  });
  web.on("/padd", HTTP_POST, []() {
    if (!authOk()) return;
    String n = web.arg("n");
    n.replace("\t", " ");
    n.replace("\n", " ");
    int g = web.arg("g").toInt();
    if (n.length() && pinOk(g)) panelWrite(panelRead() + n + "\t" + g + "\n");
    panelBack();
  });
  web.on("/pdel", HTTP_POST, []() {
    if (!authOk()) return;
    String all = panelRead(), res, key = "\t" + web.arg("g");
    int a = 0;
    while (a < (int)all.length()) {
      int b = all.indexOf('\n', a);
      if (b < 0) b = all.length();
      String line = all.substring(a, b);
      if (line.length() && !line.endsWith(key)) res += line + "\n";
      a = b + 1;
    }
    panelWrite(res);
    panelBack();
  });
  web.on("/pw", HTTP_POST, []() {
    if (!authOk()) return;
    String p = web.arg("p");
    if (p.length()) {
      File f = LittleFS.open("/pw", "w");
      f.print(p);
      f.close();
    } else LittleFS.remove("/pw");
    done("Sandi disimpan", p.length() ? "Halaman ESP kini meminta sandi. Nama pengguna: admin." : "Sandi dihapus.", false);
  });
  web.on("/save", HTTP_POST, []() {
    if (!authOk()) return;
    String s = web.arg("s");
    if (!s.length()) return back();
    writeList(s + "\t" + web.arg("p") + "\n" + without(s));
    done("WiFi terkirim!", "Tekan Restart agar ESP memakai WiFi ini.", true);
  });
  web.on("/del", HTTP_POST, []() {
    if (!authOk()) return;
    writeList(without(web.arg("s")));
    back();
  });
  web.on("/cek", HTTP_POST, []() {
    if (!authOk()) return;
    done("Mengecek update", "Kalau ada versi baru, ESP akan memasang lalu restart sendiri.", false);
    delay(200);
    checkUpdate();
  });
  web.on("/restart", HTTP_POST, []() {
    if (!authOk()) return;
    done("ESP restart", "Tunggu 30 detik, lalu sambungkan iPhone ke WiFi rumah dan buka lagi ArduinoIOS.", false);
    delay(1000);
    ESP.restart();
  });
}
static bool connectWifi() {
  WiFi.mode(WIFI_STA);
#ifdef ESP32
  WiFi.setSleep(false);
#else
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
#endif
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  String all = readList();
  int a = 0, count = 0;
  while (a < (int)all.length()) {
    int b = all.indexOf('\n', a);
    if (b < 0) b = all.length();
    int t = all.indexOf('\t', a);
    multi.addAP(all.substring(a, t).c_str(), all.substring(t + 1, b).c_str());
    count++;
    a = b + 1;
  }
  for (int i = 0; count && i < 4; i++)
    if (multi.run(8000) == WL_CONNECTED) return true;
  return false;
}
static void setupMode() {
  setBoot(0);
  WiFi.mode(WIFI_AP);
  WiFi.softAP("ESP-Setup", "12345678");
  web.begin(80);
  unsigned long start = millis();
  while (millis() - start < 180000 || WiFi.softAPgetStationNum() > 0) {
    web.handleClient();
    delay(2);
  }
  ESP.restart();
}
static void checkUpdate() {
  if (WiFi.status() != WL_CONNECTED) return;
  String base = String("https://github.com/") + FW_REPO + "/releases/download/firmware/";
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(4000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, base + "version.txt")) return;
  String v = http.GET() == 200 ? http.getString() : "";
  http.end();
  v.trim();
  if (v.length() == 0 || v == FW_VERSION) return;
  Serial.println("Update ke versi " + v);
  httpUpd.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (httpUpd.update(client, base + "firmware.ino.bin") == HTTP_UPDATE_FAILED)
    Serial.println(httpUpd.getLastErrorString());
}

void setup() {
  Serial.begin(115200);
  FS_BEGIN();
  bootCount = readBoot() + 1;
  setBoot(bootCount);
  safeMode = bootCount >= 4;
  routes();
  // Tahan tombol FLASH setelah menyala untuk masuk mode setup
  pinMode(0, INPUT_PULLUP);
  delay(2000);
  if (digitalRead(0) == LOW || !connectWifi()) setupMode();
  web.begin(8080);
  MDNS.begin("arduinoios");
  Serial.println(WiFi.localIP());
  checkUpdate();
  if (!safeMode) userSetup();
  else Serial.println("Mode penyelamat: kode dijeda");
}

void loop() {
  web.handleClient();
  static unsigned long lostAt = 0;
  if (WiFi.status() != WL_CONNECTED) {
    if (!lostAt) lostAt = millis();
    if (millis() - lostAt > 60000UL) ESP.restart();
  } else lostAt = 0;
  MDNS_UPDATE();
  if (bootCount && millis() > 30000) { setBoot(0); bootCount = 0; }
  if (millis() - lastCheck > 300000UL) { checkUpdate(); lastCheck = millis(); }
  if (!safeMode) userLoop();
}
