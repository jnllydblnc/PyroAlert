# PyroAlert

PyroAlert is an ESP32-based fire and smoke monitoring system with real-time dashboard updates.

The system combines an ESP32 sensor node, MQTT telemetry, a Node.js/Express backend, PostgreSQL, Socket.IO, and a static web dashboard.

**Live frontend:** https://pyroalert-frontend.vercel.app/

**Live backend:** https://pyroalert-backend.onrender.com

## System architecture

```mermaid
flowchart LR
    A[ESP32 PyroAlert Node] -->|MQTT telemetry over TLS| B[MQTT Broker]
    B -->|Sensor JSON payload| C[Node.js and Express Backend]
    C -->|Readings, devices, alerts| D[(PostgreSQL Database)]
    C -->|Live updates via Socket.IO| E[Web Dashboard]
    E -->|REST API requests| C

    subgraph Sensors
        F[DHT22]
        G[MQ-2]
        H[Flame Sensor]
    end

    subgraph Local Hardware
        I[OLED Display]
        J[LED Indicators]
        K[Buzzer]
    end

    F --> A
    G --> A
    H --> A
    A --> I
    A --> J
    A --> K
```

## Features

- Reads temperature and humidity with a DHT22 sensor
- Reads smoke level from an MQ-2 analog sensor
- Detects flame input from a digital flame sensor
- Shows local sensor and connection status on an SSD1306 OLED display
- Controls status LEDs and a buzzer
- Publishes telemetry to an MQTT broker over TLS
- Stores devices, readings, and alerts in PostgreSQL
- Generates and resolves active flame, smoke, and temperature alerts
- Sends live sensor, device, and alert updates to the dashboard through Socket.IO
- Displays current readings, active alerts, alert history, and device status

## Repository layout

```text
PyroAlert/
├── backend/
│   ├── package.json
│   └── src/
│       ├── server.js
│       ├── config/
│       │   └── database.js
│       ├── routes/
│       │   ├── alertRoutes.js
│       │   └── deviceRoutes.js
│       └── services/
│           ├── deviceStatusService.js
│           └── mqttService.js
├── database/           # Reserved for database scripts and migrations
├── firmware/
│   └── pyroAlert/
│       ├── pyroAlert.ino
│       ├── secret.example.h
│       └── secrets.h
└── frontend/
    ├── index.html
    └── assets/
        ├── css/
        ├── images/
        └── js/
```

## Hardware

- ESP32
- DHT22 temperature and humidity sensor
- MQ-2 smoke sensor
- Digital flame sensor
- SSD1306 128x64 OLED display
- Red, yellow, and green LEDs
- Active buzzer

The firmware defines these default GPIO pins:

| Component | GPIO |
| --- | ---: |
| MQ-2 analog output | 34 |
| DHT22 data | 4 |
| Flame sensor | 27 |
| Red LED | 25 |
| Yellow LED | 26 |
| Green LED | 32 |
| Buzzer | 18 |
| OLED SDA | 21 |
| OLED SCL | 22 |

## Requirements

- ESP32 Arduino development environment
- Arduino libraries:
  - `PubSubClient`
  - `Adafruit GFX`
  - `Adafruit SSD1306`
  - `DHT sensor library`
- Node.js 18 or newer
- npm
- PostgreSQL
- An MQTT broker
- A modern web browser

## Firmware setup

1. Copy `firmware/pyroAlert/secret.example.h` to `firmware/pyroAlert/secrets.h`.
2. Add the Wi-Fi and MQTT credentials in `secrets.h`.
3. Open `firmware/pyroAlert/pyroAlert.ino` in the Arduino IDE.
4. Install the required ESP32 board support and libraries.
5. Select the ESP32 board and the correct serial port.
6. Review the MQTT broker address, TLS port, device code, and topic in the firmware.
7. Upload the sketch.

The default MQTT topic is:

```text
pyroalert/devices/PYRO-ESP32-001/telemetry
```

The firmware publishes a JSON payload every five seconds:

```json
{
  "temperature": 24.50,
  "humidity": 45.00,
  "smoke_value": 120,
  "flame_detected": false
}
```

Keep `secrets.h` private. Do not commit real Wi-Fi or MQTT credentials.

## Backend setup

From the project root:

```powershell
cd backend
Copy-Item .env.example .env
npm install
```

Configure `.env` for either local PostgreSQL or a hosted PostgreSQL database.

### Local PostgreSQL

```env
PORT=5000
NODE_ENV=development
FRONTEND_URL=http://localhost:5500

DB_MODE=local
DB_HOST=127.0.0.1
DB_PORT=5432
DB_NAME=pyroalert_db
DB_USER=postgres
DB_PASSWORD=YOUR_LOCAL_PASSWORD

MQTT_BROKER_URL=mqtt://127.0.0.1:1883
MQTT_CLIENT_ID=pyroalert_backend
MQTT_USERNAME=
MQTT_PASSWORD=

DEVICE_OFFLINE_TIMEOUT_SECONDS=90
SMOKE_ALERT_THRESHOLD=1800
TEMPERATURE_ALERT_THRESHOLD=45
```

### Hosted PostgreSQL

```env
PORT=5000
NODE_ENV=production
FRONTEND_URL=https://pyroalert-frontend.vercel.app

DB_MODE=cloud
DATABASE_URL=postgresql://user:password@host:5432/database
DB_SSL=true

MQTT_BROKER_URL=mqtts://broker.example.com:8883
MQTT_CLIENT_ID=pyroalert_backend
MQTT_USERNAME=YOUR_MQTT_USERNAME
MQTT_PASSWORD=YOUR_MQTT_PASSWORD

DEVICE_OFFLINE_TIMEOUT_SECONDS=90
SMOKE_ALERT_THRESHOLD=1800
TEMPERATURE_ALERT_THRESHOLD=45
```

Do not commit `.env`, database credentials, MQTT credentials, or TLS private values.

## Database setup

The backend requires an existing PostgreSQL database and a registered row in the `devices` table before it can store telemetry.

Expected tables:

### `devices`

```sql
CREATE TABLE devices (
  device_id SERIAL PRIMARY KEY,
  device_name VARCHAR(100) NOT NULL,
  device_code VARCHAR(50) UNIQUE NOT NULL,
  location VARCHAR(150),
  status VARCHAR(20) DEFAULT 'offline',
  last_seen TIMESTAMPTZ,
  created_at TIMESTAMPTZ DEFAULT NOW()
);
```

Register the ESP32:

```sql
INSERT INTO devices (device_name, device_code, location)
VALUES ('PyroAlert ESP32', 'PYRO-ESP32-001', 'Main area');
```

Note that the firmware device code and MQTT topic must use the same value expected by the backend:

- Firmware `DEVICE_CODE`: `PYRO-ESP32-001-ESP32`
- MQTT device code in the topic: `PYRO-ESP32-001`

### `sensor_readings`

```sql
CREATE TABLE sensor_readings (
  reading_id SERIAL PRIMARY KEY,
  device_id INTEGER NOT NULL REFERENCES devices(device_id),
  temperature NUMERIC(6,2) NOT NULL,
  humidity NUMERIC(6,2) NOT NULL,
  smoke_value INTEGER NOT NULL,
  flame_detected BOOLEAN NOT NULL,
  recorded_at TIMESTAMPTZ DEFAULT NOW()
);
```

### `alerts`

```sql
CREATE TABLE alerts (
  alert_id SERIAL PRIMARY KEY,
  device_id INTEGER NOT NULL REFERENCES devices(device_id),
  alert_type VARCHAR(50) NOT NULL,
  severity VARCHAR(20) NOT NULL,
  message TEXT NOT NULL,
  status VARCHAR(20) DEFAULT 'active',
  created_at TIMESTAMPTZ DEFAULT NOW(),
  resolved_at TIMESTAMPTZ
);
```

The database folder is currently reserved for schema and migration scripts; no migration runner is configured.

## Start the backend

```powershell
cd backend
npm start
```

For automatic restarts during development:

```powershell
npm run dev
```

The backend listens on `0.0.0.0:<PORT>` and defaults to port `5000`.

## API

Live API base:

```text
https://pyroalert-backend.onrender.com
```

| Method | Endpoint | Description |
| --- | --- | --- |
| `GET` | `/` | Backend status |
| `GET` | `/api/health` | Health check and server timestamp |
| `GET` | `/api/devices` | List all devices |
| `GET` | `/api/devices/:id` | Get a device by numeric ID |
| `GET` | `/api/alerts` | List active alerts |
| `GET` | `/api/alerts/history` | List all alerts, newest first |

## MQTT and alert behavior

The backend subscribes to:

```text
pyroalert/devices/+/telemetry
```

Incoming telemetry is validated before it is saved:

- Temperature: `-40` to `125`
- Humidity: `0` to `100`
- Smoke value: integer from `0` to `4095`
- Flame detected: boolean

The default alert thresholds are:

| Alert | Condition | Severity |
| --- | --- | --- |
| `FLAME_DETECTED` | `flame_detected === true` | `critical` |
| `HIGH_SMOKE` | Smoke value at or above threshold | `high` |
| `HIGH_TEMPERATURE` | Temperature at or above threshold | `high` |

An alert is created only once while it remains active. An alert is resolved after the corresponding condition stops.

A device is marked offline after it has not published telemetry for `DEVICE_OFFLINE_TIMEOUT_SECONDS` (90 seconds by default). Device status is checked every 10 seconds.

## Real-time Socket.IO events

| Event | Purpose |
| --- | --- |
| `sensor:reading` | Live sensor reading |
| `device:status` | Device online/offline status |
| `alert:new` | Newly created active alert |
| `alert:resolved` | Resolved alert |

## Frontend setup

The frontend is static and can be opened directly or served through VS Code Live Server or another local static server.

The dashboard currently connects to:

```js
const BACKEND_URL = "https://pyroalert-backend.onrender.com";
```

Update this value in `frontend/assets/js/socket.js` when running the backend locally or using a different deployment URL.

When changing the backend URL or frontend origin:

- Set `FRONTEND_URL` to the frontend origin
- Ensure the backend CORS and Socket.IO origins allow that frontend
- Serve the frontend over HTTP(S) consistently with the backend configuration

## Deployment notes

- Use a TLS MQTT connection (`mqtts://`) for a hosted broker.
- Use a cloud PostgreSQL `DATABASE_URL` with `DB_SSL=true` when the provider requires SSL.
- Configure the ESP32 broker, MQTT topic, device code, Wi-Fi credentials, and broker credentials for the target network.
- Keep hosted database and MQTT credentials in deployment environment variables.
- Update `BACKEND_URL` in the frontend after deploying or changing the backend hostname.

## Troubleshooting

- **Backend cannot connect to PostgreSQL:** Verify `DB_MODE`, database credentials, SSL settings, network access, and that the required tables exist.
- **MQTT telemetry is not received:** Check the broker URL, protocol, credentials, TLS certificate, topic name, and ESP32 serial output.
- **The device remains unregistered:** Insert the MQTT device code into the `devices` table.
- **The dashboard cannot connect:** Verify the backend URL in `frontend/assets/js/socket.js`, backend availability, CORS configuration, and frontend origin.
- **No alerts are created:** Confirm the MQTT payload format and that a matching registered device exists.
- **The device is marked offline:** Check ESP32 Wi-Fi and MQTT connectivity and increase `DEVICE_OFFLINE_TIMEOUT_SECONDS` if needed.
