
import "dotenv/config";
import pg from "pg";

const { Pool } = pg;

// =========================================
// DATABASE MODE
// =========================================

const isCloud = process.env.DB_MODE === "cloud";

if (isCloud && !process.env.DATABASE_URL) {
  throw new Error(
    "DATABASE_URL is required in cloud database mode."
  );
}

// =========================================
// DATABASE CONFIGURATION
// =========================================

const databaseConfig = isCloud
  ? {
      connectionString: process.env.DATABASE_URL,
      ssl:
        process.env.DB_SSL === "true"
          ? {
              rejectUnauthorized: true
            }
          : false
    }
  : {
      host: process.env.DB_HOST,
      port: Number(process.env.DB_PORT || 5432),
      database: process.env.DB_NAME,
      user: process.env.DB_USER,
      password: process.env.DB_PASSWORD
    };

// =========================================
// CONNECTION POOL
// =========================================

export const pool = new Pool({
  ...databaseConfig,

  max: 10,
  idleTimeoutMillis: 30000,
  connectionTimeoutMillis: 15000,
  keepAlive: true
});

// =========================================
// DATABASE CONNECTION EVENT
// =========================================

pool.on("connect", () => {
  console.log(
    "PostgreSQL connection established."
  );
});

// =========================================
// DATABASE ERROR HANDLER
// =========================================

pool.on("error", (error) => {
  console.error(
    "Unexpected PostgreSQL pool error:",
    error
  );
});

// =========================================
// TEST DATABASE CONNECTION
// =========================================

export async function testDatabaseConnection() {
  try {
    console.log(
      `Database mode: ${isCloud ? "CLOUD" : "LOCAL"}`
    );

    const result = await pool.query(`
      SELECT
        current_database() AS database,
        current_user AS username,
        NOW() AS time
    `);

    console.log(
      `Connected to database: ${result.rows[0].database}`
    );

    console.log(
      `Database user: ${result.rows[0].username}`
    );

    console.log(
      `Database server time: ${result.rows[0].time}`
    );

    return result.rows[0];

  } catch (error) {
    console.error(
      "PostgreSQL connection test failed:",
      error
    );

    throw error;
  }
}
