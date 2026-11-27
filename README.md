# PyroAlert

PyroAlert is a real-time fire and smoke monitoring system for IoT sensors. The project combines:

- a Node.js + Express backend
- PostgreSQL persistence
- MQTT telemetry ingestion
- Socket.IO live updates for a web dashboard
- a static frontend dashboard for monitoring sensor conditions and alerts

This repository is currently structured as a working prototype for a fire detection and monitoring dashboard.

## Project structure

- `backend/` — Express API, PostgreSQL connection, MQTT listeners, and Socket.IO server.
- `frontend/` — static dashboard built with HTML, Bootstrap, and JavaScript.
- `database/` — intended for database scripts and schema files.
- `esp32/` — intended for ESP32 firmware or hardware integration.
- `docs/` — project documentation and design notes.

## Features

- MQTT topic subscription for sensor telemetry
- PostgreSQL storage for device and sensor data
- device online/offline monitoring based on heartbeat/last-seen timestamps
- active alert generation for flame, smoke, and temperature triggers
- real-time dashboard updates through Socket.IO
- responsive monitoring UI with charts and alert summaries

## Requirements

- Node.js 18+
- npm
- PostgreSQL
- an MQTT broker such as Mosquitto
- a browser to open the dashboard

## Backend setup

From the project root:

```powershell
cd backend
Copy-Item .env.example .env
npm install
```

Edit `backend/.env` and set the values for your database and broker.

Example configuration:

```env
PORT=5000
FRONTEND_URL=http://localhost:5500/frontend
DB_HOST=localhost
DB_PORT=5432
DB_NAME=pyroalert_db
DB_USER=postgres
DB_PASSWORD=your_database_password
MQTT_BROKER_URL=mqtt://localhost:1883
MQTT_CLIENT_ID=pyroalert_backend
MQTT_USERNAME=
MQTT_PASSWORD=
```

Keep `.env` local and do not commit it.

## Database setup

The backend expects PostgreSQL tables for devices, sensor readings, and alerts.

A minimal schema is:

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

CREATE TABLE sensor_readings (
  reading_id SERIAL PRIMARY KEY,
  device_id INTEGER NOT NULL REFERENCES devices(device_id),
  temperature DECIMAL(5,2) NOT NULL,
  humidity DECIMAL(5,2) NOT NULL,
  smoke_value INTEGER NOT NULL,
  flame_detected BOOLEAN NOT NULL,
  recorded_at TIMESTAMPTZ DEFAULT NOW()
);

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

The backend will fail to start if these tables are missing or if the configured PostgreSQL database is unavailable.

## Start the backend

Use development mode:

```powershell
cd backend
npm run dev
```

Or run the server directly:

```powershell
cd backend
npm start
```

By default, the API listens on port `5000`.

## API endpoints

- `GET /api/health` — returns backend health and timestamp
- `GET /api/devices` — returns all registered devices
- `GET /api/devices/:id` — returns a single device by ID
- `GET /api/alerts` — returns active alerts

## MQTT telemetry format

The backend listens for telemetry on:

```text
pyroalert/devices/<device_code>/telemetry
```

Example JSON payload:

```json
{
  "temperature": 24.5,
  "humidity": 45,
  "smoke_value": 120,
  "flame_detected": false
}
```

Validation is enforced in the backend:

- temperature: `-40` to `125`
- humidity: `0` to `100`
- smoke_value: integer from `0` to `4095`
- flame_detected: boolean

Valid telemetry is stored in PostgreSQL and broadcast to the frontend as the `sensor:reading` Socket.IO event.

## Alert behavior

The backend can generate alerts for:

- `FLAME_DETECTED`
- `HIGH_SMOKE`
- `HIGH_TEMPERATURE`

Alert conditions are resolved when the corresponding condition is no longer active.

## Run the frontend dashboard

The frontend is a static site under `frontend/`.

From the project root, open `frontend/index.html` in a browser, or serve the folder with any lightweight static server such as VS Code Live Server.

Important: the frontend currently connects to a hardcoded backend URL in `frontend/assets/js/socket.js`:

```js
const BACKEND_URL = "http://192.168.0.102:5000";
```

Update that URL to match your backend host if it is running on another machine or port.

## Environment notes

The application is configured for local development. For network deployment, update:

- `FRONTEND_URL` in `backend/.env`
- `BACKEND_URL` in `frontend/assets/js/socket.js`
- PostgreSQL host and MQTT broker addresses as needed

## Troubleshooting

- If the backend fails to start, confirm PostgreSQL is running and the database exists.
- If telemetry is not appearing, verify the MQTT broker is active and the topic is `pyroalert/devices/<device_code>/telemetry`.
- If the dashboard cannot connect, ensure the frontend is pointing to the correct backend URL and the backend is listening on the expected port.

## Current status

This project is a functional prototype for fire and smoke monitoring. It includes the backend logic, live alert handling, database integration, and a browser dashboard. ESP32 firmware and database migration scripts are still planned or pending.
