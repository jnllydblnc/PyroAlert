import "dotenv/config";

import express from "express";
import cors from "cors";
import helmet from "helmet";
import morgan from "morgan";
import { createServer } from "http";
import { Server } from "socket.io";

import { testDatabaseConnection } from "./config/database.js";
import deviceRoutes from "./routes/deviceRoutes.js";
import alertRoutes from "./routes/alertRoutes.js";
import { initializeMqtt } from "./services/mqttService.js";
import { initializeDeviceStatusMonitor } from "./services/deviceStatusService.js";

// =========================================
// EXPRESS AND HTTP SERVER
// =========================================

const app = express();
const httpServer = createServer(app);

const PORT = process.env.PORT || 5000;

// =========================================
// SOCKET.IO CONFIGURATION
// =========================================

const io = new Server(httpServer, {
  cors: {
    origin: [
      process.env.FRONTEND_URL || "http://localhost:5500",
      "http://localhost:5500",
      "http://127.0.0.1:5500"
    ],
    methods: ["GET", "POST"]
  }
});

// =========================================
// MIDDLEWARE
// =========================================

app.use(helmet());
app.use(cors());
app.use(express.json());
app.use(morgan("dev"));

// =========================================
// API ROUTES
// =========================================

app.use("/api/devices", deviceRoutes);
app.use("/api/alerts", alertRoutes);

// =========================================
// ROOT ROUTE
// =========================================

app.get("/", (req, res) => {
  res.json({
    success: true,
    message: "PyroAlert Backend is running"
  });
});

// =========================================
// HEALTH CHECK
// =========================================

app.get("/api/health", (req, res) => {
  res.json({
    success: true,
    message: "PyroAlert Backend is running",
    timestamp: new Date().toISOString()
  });
});

// =========================================
// SOCKET.IO CONNECTION
// =========================================

io.on("connection", (socket) => {
  console.log(`Dashboard connected: ${socket.id}`);

  socket.on("disconnect", (reason) => {
    console.log(
      `Dashboard disconnected: ${socket.id}`,
      reason
    );
  });
});

// =========================================
// START SERVER
// =========================================

async function startServer() {
  try {
    console.log("================================");
    console.log("     PYROALERT BACKEND");
    console.log("================================");

    console.log("Connecting to PostgreSQL...");

    await testDatabaseConnection();

    console.log("Initializing MQTT service...");
    console.log(
      "MQTT Broker:",
      process.env.MQTT_BROKER_URL
    );

    initializeMqtt(io);

    console.log("Initializing device status monitor...");

    initializeDeviceStatusMonitor(io);

    httpServer.listen(PORT, "0.0.0.0", () => {
      console.log("================================");
      console.log("PyroAlert backend started");
      console.log(`Local: http://localhost:${PORT}`);
      console.log(`Port: ${PORT}`);
      console.log("================================");
    });

  } catch (error) {
    console.error("Backend initialization failed:");
    console.error(error);
    process.exit(1);
  }
}

startServer();