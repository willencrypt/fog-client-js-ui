const { spawn } = require("child_process");
const fs = require("fs");
const path = require("path");

const ROOT = path.resolve(__dirname, "../../..");
const BIN_DIR = process.env.WARD_BIN_DIR || path.join(ROOT, "build/examples");
const DATA_DIR = process.env.WARD_DATA_DIR || path.join(__dirname, "..", ".data");
const FOG_BIN = process.env.FOG_BIN || path.join(process.env.HOME || "", ".local/bin/fog");
const CALLBACK_AT = 12;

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

function requireNonNeg(name, value) {
  const n = Number(value);
  if (!Number.isFinite(n) || n < 0) {
    throw new Error(`${name} must be a number of 0 or more`);
  }
  return n;
}

async function runWard({ missed, er, meds, age, onLog }) {
  const features = {
    missed: requireNonNeg("missed appointments", missed),
    er: requireNonNeg("ER visits", er),
    meds: requireNonNeg("active meds", meds),
    age: Number(age),
  };
  if (!Number.isFinite(features.age) || features.age <= 0) {
    throw new Error("age must be a number greater than 0");
  }

  fs.mkdirSync(DATA_DIR, { recursive: true });

  const client = path.join(BIN_DIR, "ward_client");
  const server = path.join(BIN_DIR, "ward_server");
  const decrypt = path.join(BIN_DIR, "ward_decrypt");
  for (const bin of [client, server, decrypt]) {
    if (!fs.existsSync(bin)) {
      throw new Error(`missing ${bin} — rebuild with cmake --build build --target ward_client`);
    }
  }

  onLog?.("Encrypting clinical features on this machine…\n");
  await run(
    client,
    [
      DATA_DIR,
      String(features.missed),
      String(features.er),
      String(features.meds),
      String(features.age),
    ],
    { onLog },
  );

  onLog?.("Submitting encrypted outreach score to Fog…\n");
  await run(FOG_BIN, ["submit", server, DATA_DIR, "--hollow", "--target=FOG"], {
    onLog,
  });

  onLog?.("Decrypting the score locally…\n");
  const { stdout } = await run(decrypt, [DATA_DIR], { onLog });
  const raw = parseResult(stdout);
  const score = Number(raw.score);
  const callback = score >= CALLBACK_AT;
  return {
    score,
    callback,
    threshold: CALLBACK_AT,
    ...features,
  };
}

module.exports = { run: runWard, CALLBACK_AT, DATA_DIR, BIN_DIR };
