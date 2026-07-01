#include "portal.h"
#include "config.h"
#include "portal_logic.h"
#include "ota_logic.h"
#include <Update.h>

Portal::Portal(Settings &settings) : _settings(settings), _server(CONFIG_PORT), _mode(PORTAL_SETUP), _setupDone(false) {}

bool Portal::setupComplete() { return _setupDone; }

// ── Setup AP mode (first boot, no config) ──

void Portal::beginSetup() {
    _mode = PORTAL_SETUP;
    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
    WiFi.softAP(AP_SSID, AP_PASSWORD);
    Serial.printf("AP started: %s / %s\n", AP_SSID, AP_PASSWORD);
    Serial.printf("Config portal: http://%s\n", WiFi.softAPIP().toString().c_str());

    _dns.start(53, "*", AP_IP);
    setupRoutes();
    _server.begin();
}

// ── Local mode (running alongside normal operation) ──

void Portal::beginLocal(const String &devicePassword) {
    _mode = PORTAL_LOCAL;
    _devicePassword = devicePassword;
    _authToken = "";
    localRoutes();
    _server.begin();
    Serial.printf("Local portal: http://%s\n", WiFi.localIP().toString().c_str());
}

void Portal::loop() {
    if (_mode == PORTAL_SETUP) _dns.processNextRequest();
    _server.handleClient();
}

// ── HTML helpers ──

String Portal::htmlHeader(const String &title) {
    return R"(<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>)" + title + R"(</title><style>
*{margin:0;padding:0;box-sizing:border-box}
body{font-family:-apple-system,system-ui,sans-serif;background:#0f172a;color:#e2e8f0;min-height:100vh;display:flex;justify-content:center;padding:24px}
.wrap{width:100%;max-width:480px}
h1{font-size:22px;margin-bottom:8px}
p.sub{color:#94a3b8;font-size:13px;margin-bottom:24px}
.card{background:#1e293b;border:1px solid #334155;border-radius:12px;padding:24px;margin-bottom:16px}
.card h2{font-size:14px;color:#94a3b8;text-transform:uppercase;letter-spacing:1px;margin-bottom:16px;padding-bottom:8px;border-bottom:1px solid #334155}
label{display:block;font-size:13px;color:#94a3b8;margin-bottom:4px}
input,select{width:100%;padding:10px 12px;background:#0f172a;border:1px solid #334155;border-radius:8px;color:#e2e8f0;font-size:14px;margin-bottom:14px}
input:focus{outline:none;border-color:#3b82f6}
button,.btn{display:block;width:100%;padding:12px;background:#3b82f6;color:#fff;border:none;border-radius:8px;font-size:15px;font-weight:600;cursor:pointer;text-align:center;text-decoration:none;margin-bottom:10px}
button:hover,.btn:hover{opacity:.9}
.btn-red{background:#ef4444}
.btn-gray{background:#334155}
.msg{padding:12px;border-radius:8px;margin-bottom:16px;font-size:14px}
.msg-ok{background:#064e3b;border:1px solid #22c55e;color:#22c55e}
.msg-err{background:#450a0a;border:1px solid #ef4444;color:#ef4444}
.row{display:flex;justify-content:space-between;padding:8px 0;border-bottom:1px solid #334155;font-size:14px}
.row:last-child{border:none}
.row .lbl{color:#94a3b8}
.row .val{font-weight:600}
.wifi-list{margin-bottom:14px}
.wifi-item{padding:8px 12px;background:#0f172a;border:1px solid #334155;border-radius:6px;margin-bottom:4px;cursor:pointer;font-size:13px;display:flex;justify-content:space-between}
.wifi-item:hover{border-color:#3b82f6}
.note{font-size:12px;color:#64748b;margin-top:-8px;margin-bottom:14px}
</style></head><body><div class="wrap">)";
}

String Portal::htmlFooter() {
    return "</div></body></html>";
}

// ── Setup mode routes ──

void Portal::setupRoutes() {
    _server.on("/", HTTP_GET, [this]() { handleSetupPage(); });
    _server.on("/save", HTTP_POST, [this]() { handleSetupSave(); });
    _server.on("/scan", HTTP_GET, [this]() {
        int n = WiFi.scanNetworks();
        String json = "[";
        for (int i = 0; i < n; i++) {
            if (i > 0) json += ",";
            json += "{\"ssid\":\"" + WiFi.SSID(i) + "\",\"rssi\":" + String(WiFi.RSSI(i)) + ",\"enc\":" + String(WiFi.encryptionType(i) != WIFI_AUTH_OPEN) + "}";
        }
        json += "]";
        _server.send(200, "application/json", json);
    });
    _server.onNotFound([this]() { handleNotFound(); });
}

void Portal::handleSetupPage() {
    String html = htmlHeader("Solar Inverter — Setup");
    html += R"(<h1>Solar Inverter Setup</h1>
<p class="sub">Налаштування пристрою. Підключіть до WiFi та вкажіть токен авторизації.</p>
<form method="POST" action="/save">

<div class="card">
<h2>WiFi мережа</h2>
<div id="wifiList" class="wifi-list"><div style="color:#64748b;font-size:13px">Сканування мереж...</div></div>
<label>SSID</label>
<input name="wifi_ssid" id="ssid" required>
<label>Пароль WiFi</label>
<input name="wifi_pass" type="password">
</div>

<div class="card">
<h2>Firebase</h2>
<label>Database URL</label>
<input name="fb_host" placeholder="your-project.firebaseio.com" required>
<p class="note">Realtime Database → вгорі сторінки (без https://)</p>
<label>API Key</label>
<input name="fb_key" placeholder="AIza..." required>
<p class="note">Project Settings → General → Web API Key</p>
<label>Cloud Functions URL</label>
<input name="fn_host" placeholder="https://authdevice-xxxx.a.run.app" required>
<p class="note">URL функції authDevice (після firebase deploy --only functions)</p>
</div>

<div class="card">
<h2>Пристрій</h2>
<label>Назва пристрою</label>
<input name="dev_name" placeholder="Інвертор дах / Інвертор гараж" required>
<p class="note">Відображається в веб-панелі. Має бути унікальною.</p>
<label>Токен авторизації</label>
<input name="dev_token" placeholder="xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx" required>
<p class="note">Згенерований в Firebase Console → Realtime Database → device_tokens</p>
</div>

<div class="card">
<h2>Захист</h2>
<label>Пароль для локального доступу</label>
<input name="dev_pass" type="password" minlength="4" required>
<p class="note">Для входу на локальну панель пристрою (http://IP). Мінімум 4 символи.</p>
</div>

<button type="submit">Зберегти та перезапустити</button>
</form>

<script>
fetch('/scan').then(r=>r.json()).then(nets=>{
  const el=document.getElementById('wifiList');
  if(!nets.length){el.innerHTML='<div style="color:#64748b;font-size:13px">Мереж не знайдено</div>';return}
  el.innerHTML='';
  nets.sort((a,b)=>b.rssi-a.rssi);
  nets.forEach(n=>{
    const d=document.createElement('div');
    d.className='wifi-item';
    const bars=n.rssi>-50?'████':n.rssi>-65?'███░':n.rssi>-75?'██░░':'█░░░';
    d.innerHTML='<span>'+(n.enc?'🔒 ':'')+n.ssid+'</span><span style="color:#64748b;font-size:11px">'+bars+' '+n.rssi+'</span>';
    d.onclick=()=>{document.getElementById('ssid').value=n.ssid};
    el.appendChild(d);
  });
});
</script>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);
}

void Portal::handleSetupSave() {
    DeviceSettings s;
    s.wifiSSID = _server.arg("wifi_ssid");
    s.wifiPassword = _server.arg("wifi_pass");
    s.firebaseHost = _server.arg("fb_host");
    s.firebaseApiKey = _server.arg("fb_key");
    s.functionsHost = _server.arg("fn_host");
    s.deviceToken = _server.arg("dev_token");
    s.deviceName = _server.arg("dev_name");
    s.devicePassword = _server.arg("dev_pass");
    s.configured = true;

    if (!portal::isSetupValid(s.wifiSSID.c_str(), s.firebaseHost.c_str(), s.firebaseApiKey.c_str(),
                               s.deviceToken.c_str(), s.deviceName.c_str(), s.devicePassword.c_str())) {
        String html = htmlHeader("Error");
        html += R"(<div class="msg msg-err">Заповніть всі обов'язкові поля. Пароль — мінімум 4 символи.</div>
<a href="/" class="btn btn-gray">Назад</a>)";
        html += htmlFooter();
        _server.send(400, "text/html", html);
        return;
    }

    _settings.save(s);

    String html = htmlHeader("Збережено");
    html += R"(<div class="msg msg-ok">Налаштування збережено! Пристрій перезавантажується...</div>
<p class="sub">Підключіться до вашої WiFi мережі і відкрийте IP-адресу пристрою.</p>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);

    delay(2000);
    ESP.restart();
}

// ── Local mode routes (password-protected) ──

String Portal::generateToken() {
    char buf[17];
    for (int i = 0; i < 16; i++) buf[i] = "abcdefghijklmnopqrstuvwxyz0123456789"[random(36)];
    buf[16] = 0;
    return String(buf);
}

bool Portal::checkAuth() {
    if (_devicePassword.isEmpty()) return true;
    String cookie = _server.header("Cookie");
    return portal::cookieHasToken(cookie.c_str(), _authToken.c_str());
}

void Portal::localRoutes() {
    const char *hdrs[] = {"Cookie"};
    _server.collectHeaders(hdrs, 1);

    _server.on("/", HTTP_GET, [this]() {
        if (!checkAuth()) {
            handleLocalLogin();
        } else {
            handleLocalStatus();
        }
    });
    _server.on("/login", HTTP_POST, [this]() {
        String pass = _server.arg("password");
        if (pass == _devicePassword) {
            _authToken = generateToken();
            _server.sendHeader("Set-Cookie", "token=" + _authToken + "; Path=/; HttpOnly; SameSite=Strict");
            _server.sendHeader("Location", "/");
            _server.send(302);
        } else {
            String html = htmlHeader("Login");
            html += R"(<div class="msg msg-err">Невірний пароль</div>)";
            html += loginForm();
            html += htmlFooter();
            _server.send(401, "text/html", html);
        }
    });
    _server.on("/settings", HTTP_GET, [this]() {
        if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }
        handleLocalSettings();
    });
    _server.on("/settings", HTTP_POST, [this]() {
        if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }
        handleLocalSettingsSave();
    });
    _server.on("/ota", HTTP_GET, [this]() {
        if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }
        handleOtaPage();
    });
    _server.on("/ota", HTTP_POST, [this]() { handleOtaUpload(); }, [this]() { handleOtaUploadComplete(); });
    _server.on("/reboot", HTTP_POST, [this]() {
        if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }
        handleLocalReboot();
    });
    _server.on("/reset", HTTP_POST, [this]() {
        if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }
        handleLocalReset();
    });
    _server.on("/logout", HTTP_GET, [this]() {
        _authToken = "";
        _server.sendHeader("Set-Cookie", "token=; Path=/; Max-Age=0");
        _server.sendHeader("Location", "/");
        _server.send(302);
    });
}

String Portal::loginForm() {
    return R"(<h1>Solar Inverter</h1>
<p class="sub">Введіть пароль пристрою для доступу до локальної панелі.</p>
<form method="POST" action="/login">
<div class="card">
<label>Пароль пристрою</label>
<input name="password" type="password" autofocus required>
<button type="submit">Увійти</button>
</div>
</form>)";
}

void Portal::handleLocalLogin() {
    String html = htmlHeader("Login — Solar Inverter");
    html += loginForm();
    html += htmlFooter();
    _server.send(200, "text/html", html);
}

// Forward declaration — actual status values filled by main.cpp via extern
extern float g_pvPower, g_battVoltage, g_gridVoltage, g_loadPower;
extern int g_battPercent, g_loadPercent, g_temperature;
extern String g_mode, g_deviceName, g_deviceId;
extern bool g_inverterOnline;

void Portal::handleLocalStatus() {
    String html = htmlHeader("Solar Inverter");
    html += "<h1>" + g_deviceName + "</h1><p class=\"sub\">ID: " + g_deviceId + "</p>";

    html += "<div class=\"card\"><h2>Стан інвертора</h2>";
    html += "<div class=\"row\"><span class=\"lbl\">Режим</span><span class=\"val\">" + g_mode + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">PV потужність</span><span class=\"val\">" + String(g_pvPower, 0) + " W</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Батарея</span><span class=\"val\">" + String(g_battVoltage, 1) + " V (" + String(g_battPercent) + "%)</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Мережа</span><span class=\"val\">" + String(g_gridVoltage, 0) + " V</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Навантаження</span><span class=\"val\">" + String(g_loadPower, 0) + " W (" + String(g_loadPercent) + "%)</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Температура</span><span class=\"val\">" + String(g_temperature) + " °C</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">WiFi RSSI</span><span class=\"val\">" + String(WiFi.RSSI()) + " dBm</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">IP</span><span class=\"val\">" + WiFi.localIP().toString() + "</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Uptime</span><span class=\"val\">" + String(millis() / 60000) + " хв</span></div>";
    html += "<div class=\"row\"><span class=\"lbl\">Версія прошивки</span><span class=\"val\">" FIRMWARE_VERSION "</span></div>";
    html += "</div>";

    html += R"(<a href="/settings" class="btn btn-gray">Налаштування</a>
<a href="/ota" class="btn btn-gray">Оновити прошивку</a>
<a href="/logout" class="btn btn-gray">Вийти</a>)";

    html += htmlFooter();
    _server.send(200, "text/html", html);
}

void Portal::handleLocalSettings() {
    DeviceSettings s;
    _settings.load(s);

    String html = htmlHeader("Налаштування");
    html += "<h1>Налаштування</h1><p class=\"sub\">Зміна конфігурації пристрою</p>";

    html += R"HTML(<form method="POST" action="/settings">
<div class="card"><h2>WiFi</h2>
<label>SSID</label><input name="wifi_ssid" value=")HTML" + s.wifiSSID + R"HTML(" required>
<label>Пароль WiFi</label><input name="wifi_pass" type="password" placeholder="(не змінювати)">
</div>
<div class="card"><h2>Firebase</h2>
<label>Database URL</label><input name="fb_host" value=")HTML" + s.firebaseHost + R"HTML(" required>
<label>API Key</label><input name="fb_key" value=")HTML" + s.firebaseApiKey + R"HTML(" required>
<label>Cloud Functions URL</label><input name="fn_host" value=")HTML" + s.functionsHost + R"HTML(" required>
</div>
<div class="card"><h2>Пристрій</h2>
<label>Назва</label><input name="dev_name" value=")HTML" + s.deviceName + R"HTML(" required>
<label>Токен</label><input name="dev_token" value=")HTML" + s.deviceToken + R"HTML(" required>
</div>
<div class="card"><h2>Захист</h2>
<label>Новий пароль пристрою</label><input name="dev_pass" type="password" placeholder="(не змінювати)">
</div>
<button type="submit">Зберегти та перезапустити</button>
</form>
<a href="/ota" class="btn btn-gray" style="margin-top:8px">Оновити прошивку</a>
<form method="POST" action="/reboot" style="margin-top:8px"><button type="submit" class="btn-gray">Перезавантажити</button></form>
<form method="POST" action="/reset" style="margin-top:8px" onsubmit="return confirm('Скинути ВСІ налаштування? Пристрій перейде в режим точки доступу.')">
<button type="submit" class="btn-red">Скинути до заводських</button></form>
<a href="/" class="btn btn-gray" style="margin-top:8px">Назад</a>)HTML";

    html += htmlFooter();
    _server.send(200, "text/html", html);
}

void Portal::handleLocalSettingsSave() {
    DeviceSettings current;
    _settings.load(current);

    current.wifiSSID = _server.arg("wifi_ssid");
    if (_server.arg("wifi_pass").length() > 0) current.wifiPassword = _server.arg("wifi_pass");
    current.firebaseHost = _server.arg("fb_host");
    current.firebaseApiKey = _server.arg("fb_key");
    current.functionsHost = _server.arg("fn_host");
    current.deviceToken = _server.arg("dev_token");
    current.deviceName = _server.arg("dev_name");
    if (_server.arg("dev_pass").length() >= 4) current.devicePassword = _server.arg("dev_pass");

    _settings.save(current);

    String html = htmlHeader("Збережено");
    html += R"(<div class="msg msg-ok">Налаштування збережено! Перезавантаження...</div>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);

    delay(2000);
    ESP.restart();
}

void Portal::handleLocalReboot() {
    String html = htmlHeader("Reboot");
    html += R"(<div class="msg msg-ok">Перезавантаження...</div>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);
    delay(1000);
    ESP.restart();
}

void Portal::handleLocalReset() {
    _settings.factoryReset();
    String html = htmlHeader("Reset");
    html += R"(<div class="msg msg-ok">Налаштування скинуто. Пристрій переходить в режим точки доступу...</div>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);
    delay(2000);
    ESP.restart();
}

void Portal::handleOtaPage() {
    String html = htmlHeader("Оновлення прошивки");
    html += "<h1>Оновлення прошивки</h1><p class=\"sub\">Поточна версія: " FIRMWARE_VERSION "</p>";
    if (_otaError.length() > 0) {
        html += "<div class=\"msg msg-err\">" + _otaError + "</div>";
        _otaError = "";
    }
    html += R"(<div class="card">
<form method="POST" action="/ota" enctype="multipart/form-data">
<label>Файл прошивки (.bin)</label>
<input type="file" name="firmware" accept=".bin" required>
<button type="submit">Завантажити та оновити</button>
</form>
</div>
<a href="/settings" class="btn btn-gray">Назад</a>)";
    html += htmlFooter();
    _server.send(200, "text/html", html);
}

void Portal::handleOtaUpload() {
    if (!checkAuth()) { _server.sendHeader("Location", "/"); _server.send(302); return; }

    bool ok = _otaError.isEmpty() && !Update.hasError();
    String html = htmlHeader(ok ? "Оновлено" : "Помилка оновлення");
    if (ok) {
        html += R"(<div class="msg msg-ok">Прошивку оновлено! Пристрій перезавантажується...</div>)";
    } else {
        String err = _otaError.length() > 0 ? _otaError : String(Update.errorString());
        html += "<div class=\"msg msg-err\">Помилка оновлення: " + err + "</div>"
                "<a href=\"/ota\" class=\"btn btn-gray\">Спробувати ще раз</a>";
    }
    html += htmlFooter();
    _server.send(200, "text/html", html);

    if (ok) {
        delay(1500);
        ESP.restart();
    }
}

void Portal::handleOtaUploadComplete() {
    if (!checkAuth()) return;

    HTTPUpload &upload = _server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        _otaError = "";
        Serial.printf("OTA upload start: %s\n", upload.filename.c_str());
        if (!ota::hasBinExtension(upload.filename.c_str())) {
            _otaError = "Файл має бути .bin";
        } else if (!Update.begin(ESP.getFreeSketchSpace())) {
            _otaError = "Недостатньо місця для оновлення";
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (_otaError.length() > 0) return;
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            _otaError = "Помилка запису прошивки";
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (_otaError.length() > 0) return;
        if (!ota::isUploadSizeValid(upload.totalSize, ESP.getFreeSketchSpace())) {
            _otaError = "Файл завеликий для вільного розділу";
        } else if (!Update.end(true)) {
            _otaError = "Помилка завершення оновлення: " + String(Update.errorString());
        } else {
            Serial.printf("OTA update complete: %u bytes\n", upload.totalSize);
        }
    }
}

void Portal::handleNotFound() {
    _server.sendHeader("Location", "http://" + AP_IP.toString());
    _server.send(302);
}
