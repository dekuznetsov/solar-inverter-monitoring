# Solar Inverter Monitor — Daxtromn 6.2kW

Віддалене керування та моніторинг гібридного інвертора Daxtromn 6.2kW через ESP32 + Firebase.

## Архітектура

![Архітектура](docs/architecture.svg)

## Апаратне забезпечення

### Компоненти

| Компонент | Кількість | Призначення |
|-----------|-----------|-------------|
| ESP32 DevKit V1 | 1 | Мікроконтролер з WiFi |
| MAX3232 модуль | 1 | Конвертер рівнів TTL 3.3V ↔ RS232 |
| 1N5819 (діод Шотткі) | 2 | Об'єднання живлення з Pin 7+8 |
| AMS1117-3.3 (LDO) | 1 | Стабілізатор 3.3V (або DC-DC MP2307) |
| Конденсатор 2200µF 16V | 1 | Буфер для WiFi TX піків |
| Конденсатор 100µF 10V | 1 | Вихідний фільтр стабілізатора |
| Кабель з RJ45 (патч-корд) | 1 | Підключення до інвертора |

### Розпіновка RJ45 (PowMr / Voltronic)

![Розпіновка RJ45](docs/rj45-pinout.svg)

### Схема підключення

![Схема підключення](docs/wiring-diagram.svg)

Живлення знімається з Pin 7 та Pin 8 (12V) порту RJ45 інвертора — аналогічно китайським WiFi-реєстраторам (ShineWiFi, Solarman тощо).

- Pin 7 та Pin 8 віддають 12V, ~10-20mA кожен
- Діоди D1+D2 об'єднують (OR) обидва піни — сумарно ~20-40mA
- C1 (2200µF) накопичує заряд для WiFi TX бурстів ESP32 (~300mA, 2-5мс)
- AMS1117 стабілізує до 3.3V для ESP32 та MAX3232

**Важливо:**
- **Перевірте напругу на Pin 7/8 мультиметром** перед підключенням!
- Якщо менше 7V або менше 15mA — живлення не вистачить, використайте зовнішній USB 5V
- НЕ підключайте GPIO ESP32 напряму до RS232 — тільки через MAX3232
- Baud rate: **2400**, формат **8N1**
- Використовуйте звичайний патч-корд (Ethernet кабель), обріжте один кінець і припаяйте до плати
- Після підключення до WiFi пристрій синхронізує час через NTP (`pool.ntp.org`, UTC) — timestamp'и в Firebase це реальний час, а не uptime пристрою

## Деплой

### Terraform (інфраструктура)

Terraform створює GCP проєкт, Firebase, Realtime Database, Authentication, Cloud Functions та Hosting.

Потрібен встановлений [Firebase CLI](https://firebase.google.com/docs/cli) (`npm install -g firebase-tools`, потім `firebase login`) — Terraform викликає його для seed-даних (`device_tokens`, `allowed_users`) у RTDB.

1. Скопіюйте та заповніть змінні:

```bash
cd terraform
cp terraform.tfvars.example terraform.tfvars
# відредагуйте terraform.tfvars — project_id, billing_account, device_tokens, allowed_users
```

2. Ініціалізація та деплой:

```bash
terraform init
terraform plan
terraform apply
```

3. Після `apply` — отримайте конфіг для веб-панелі та ESP32:

```bash
terraform output firebase_config    # → для web/public/index.html
terraform output auth_device_url    # → URL для captive portal ESP32
terraform output database_url       # → URL бази даних
```

4. Деплой Hosting та правил БД (Terraform створює ресурси, але Hosting контент деплоїться через Firebase CLI):

```bash
cd ../web
firebase use $(cd ../terraform && terraform output -raw project_id)
firebase deploy --only hosting,database
```

> **Google Auth:** після `terraform apply` зайдіть в Firebase Console → Authentication → Sign-in method → Google і задайте OAuth client secret (Terraform створює IdP конфігурацію, але secret потребує ручного введення).

### Без Terraform (вручну)

<details>
<summary>Ручне налаштування Firebase</summary>

1. Створіть проєкт в [Firebase Console](https://console.firebase.google.com/)
2. Увімкніть **Realtime Database** (регіон — Europe)
3. Увімкніть **Authentication** → **Google**
4. Увімкніть **Hosting**, переведіть на **Blaze plan**
5. Створіть токени пристроїв в RTDB:
   ```json
   {
     "device_tokens": {
       "будь-який-унікальний-токен": {
         "deviceId": "inverter-roof",
         "name": "Інвертор дах",
         "active": true
       }
     }
   }
   ```
6. Деплой Cloud Functions: `cd web && firebase deploy --only functions`
7. Додайте Google UID в `allowed_users`:
   ```json
   { "allowed_users": { "GOOGLE_USER_UID": true } }
   ```

</details>

### Прошивка ESP32

1. Встановіть [PlatformIO](https://platformio.org/) (VS Code розширення)
2. Підключіть ESP32 по USB
3. Завантажте прошивку:

```bash
cd firmware
pio run --target upload
pio device monitor
```

### Перше налаштування (Captive Portal)

При першому запуску (або після скидання) ESP32 запускається в режимі **точки доступу**:

1. Підключіться до WiFi мережі **`SolarInverter`** (пароль: `solar1234`)
2. Автоматично відкриється портал налаштування (або перейдіть на `http://192.168.4.1`)
3. Заповніть:
   - **WiFi** — оберіть мережу зі списку та введіть пароль
   - **Firebase** — Database URL, API Key, Cloud Functions URL
   - **Пристрій** — назва та токен авторизації (з п.6 вище)
   - **Пароль пристрою** — для локального веб-доступу (мінімум 4 символи)
4. Натисніть "Зберегти та перезапустити"

**Скидання до заводських:** затисніть кнопку **BOOT** на ESP32 на 5 секунд.

### Тестування без реального інвертора

[tools/inverter-emulator](tools/inverter-emulator/) — Python-емулятор Voltronic/Axpert протоколу, що підключається замість справжнього інвертора через RS232-сторону MAX3232 (USB-RS232 адаптер на ПК). Дозволяє тестувати прошивку та апаратний ланцюг без фізичного Daxtromn, включно зі сценаріями (втрата мережі, розряд батареї, перевантаження) та інʼєкцією помилок (таймаут, сміттєві байти, невірний CRC).

### Локальна панель

Після налаштування, пристрій доступний по IP в локальній мережі (видно в Serial Monitor):

- `http://<IP>` — логін з паролем пристрою
- Перегляд стану інвертора, зміна налаштувань, перезавантаження

### Веб-панель (Firebase Hosting)

1. Відредагуйте `web/public/index.html` — замініть `firebaseConfig`:

```javascript
const firebaseConfig = {
    apiKey: "AIza...",
    authDomain: "your-project.firebaseapp.com",
    databaseURL: "https://your-project.firebaseio.com",
    projectId: "your-project",
};
```

2. Розгорніть:

```bash
cd web
firebase deploy
```

## Функціональність

### Моніторинг (реальний час)
- Потужність PV панелей (V, A, W)
- Стан батареї (V, %, заряд/розряд)
- Напруга та частота мережі
- Навантаження (W, %)
- Температура, режим роботи
- Попередження та аварії

### Керування
- Пріоритет джерела: Utility / Solar / SBU
- Пріоритет заряду: Мережа / Сонце / Сонце+Мережа / Тільки сонце
- Максимальний струм заряду (A)
- Максимальний струм заряду від мережі (A)
- Напруга Bulk та Float заряду

### Графіки
- Потужність PV та навантаження за останню годину
- Історія в Firebase (кожні 60 секунд)

## Структура Firebase RTDB

```
device_tokens/
│   {token}: { deviceId, name, active }
│
allowed_users/
│   {uid}: true
│
devices/
└── {deviceId}/
    ├── info/          — name, ip, firmware, lastBoot
    ├── status/        — gridVoltage, pvPower, battery, load, mode, warnings
    ├── config/rating/ — номінальні параметри інвертора
    ├── commands/      — керування з веб-панелі (value, timestamp, result)
    └── history/       — історія (push кожні 60с)
```

## Протокол Voltronic

Інвертор Daxtromn використовує протокол сумісний з Voltronic/Axpert (2400 бод, 8N1):

| Команда | Опис |
|---------|------|
| `QPIGS` | Поточний стан (напруга, струм, потужність) |
| `QPIRI` | Номінальні параметри |
| `QPIWS` | Попередження та аварії |
| `QMOD`  | Поточний режим роботи |
| `POP0x` | Пріоритет виходу (0/1/2) |
| `PCP0x` | Пріоритет заряду (0/1/2/3) |
| `MNCHGC0xx` | Макс. струм заряду |
| `MUCHGC0xx` | Макс. струм заряду від мережі |
| `PCVV` | Bulk напруга заряду |
| `PBFT` | Float напруга заряду |

## Ліцензія

MIT
