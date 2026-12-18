const { spawn } = require("child_process");
const fs = require("fs");
const path = require("path");

const ROOT = path.resolve(__dirname, "../../..");
const BIN_DIR = process.env.AFFORD_BIN_DIR || path.join(ROOT, "build/examples");
const DATA_DIR = process.env.AFFORD_DATA_DIR || path.join(__dirname, "..", ".data");
const FOG_BIN = process.env.FOG_BIN || path.join(process.env.HOME || "", ".local/bin/fog");
const THRESHOLD = 0.3;

function run(cmd, args, opts = {}) {
  return new Promise((resolve, reject) => {
    const child = spawn(cmd, args, {
      cwd: opts.cwd || BIN_DIR,
      env: { ...process.env, PATH: `${path.dirname(FOG_BIN)}:${process.env.PATH}` },
    });
    let stdout = "";
    let stderr = "";
    child.stdout.on("data", (chunk) => {
      const text = chunk.toString();
      stdout += text;
      if (opts.onLog) opts.onLog(text);
    });
    child.stderr.on("data", (chunk) => {
      const text = chunk.toString();
      stderr += text;
      if (opts.onLog) opts.onLog(text);
    });
    child.on("error", reject);
    child.on("close", (code) => {
      if (code !== 0) {
        const err = new Error(`${cmd} exited ${code}`);
        err.stdout = stdout;
        err.stderr = stderr;
        reject(err);
        return;
      }
      resolve({ stdout, stderr });
    });
  });
}

function parseResult(stdout) {
  const line = stdout
    .split("\n")
    .reverse()
    .find((row) => row.startsWith("FOG_RESULT:"));
  if (!line) throw new Error("decrypt did not print FOG_RESULT");
  return JSON.parse(line.slice("FOG_RESULT:".length).trim());
}

async function runAffordability({ income, rent, onLog }) {
  const salary = Number(income);
  const monthlyRent = Number(rent);
  if (!Number.isFinite(salary) || salary <= 0) {
    throw new Error("income must be a number greater than 0");
  }
  if (!Number.isFinite(monthlyRent) || monthlyRent < 0) {
    throw new Error("rent must be a number of 0 or more");
  }

  fs.mkdirSync(DATA_DIR, { recursive: true });

  const client = path.join(BIN_DIR, "afford_client");
  const server = path.join(BIN_DIR, "afford_server");
  const decrypt = path.join(BIN_DIR, "afford_decrypt");
  for (const bin of [client, server, decrypt]) {
    if (!fs.existsSync(bin)) {
      throw new Error(`missing ${bin} — rebuild with cmake --build build --target afford_client`);
    }
  }

  onLog?.("Encrypting salary on this machine…\n");
  await run(client, [DATA_DIR, String(salary), String(monthlyRent)], { onLog });

  onLog?.("Submitting encrypted score to Fog…\n");
  await run(FOG_BIN, ["submit", server, DATA_DIR, "--hollow", "--target=FOG"], {
    onLog,
  });

  onLog?.("Decrypting the score locally…\n");
  const { stdout } = await run(decrypt, [DATA_DIR], { onLog });
  const raw = parseResult(stdout);
  const score = Number(raw.score);
  return {
    score,
    pass: score <= THRESHOLD,
    threshold: THRESHOLD,
    income: salary,
    rent: monthlyRent,
  };
}

module.exports = { run: runAffordability, THRESHOLD, DATA_DIR, BIN_DIR };
