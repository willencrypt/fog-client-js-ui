const http = require("http");
const fs = require("fs");
const path = require("path");
const { run } = require("./lib/fog");

const PORT = Number(process.env.PORT || 4174);
const PUBLIC = path.join(__dirname, "public");

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".svg": "image/svg+xml",
};

function send(res, status, body, headers = {}) {
  res.writeHead(status, {
    "Content-Type": "application/json; charset=utf-8",
    ...headers,
  });
  res.end(typeof body === "string" ? body : JSON.stringify(body));
}

function serveStatic(req, res) {
  const url = new URL(req.url, "http://127.0.0.1");
  let file = url.pathname === "/" ? "/index.html" : url.pathname;
  file = path.normalize(file).replace(/^(\.\.[/\\])+/, "");
  const full = path.join(PUBLIC, file);
  if (!full.startsWith(PUBLIC)) {
    send(res, 403, { error: "forbidden" });
    return;
  }
  fs.readFile(full, (err, data) => {
    if (err) {
      send(res, 404, { error: "not found" });
      return;
    }
    res.writeHead(200, { "Content-Type": MIME[path.extname(full)] || "text/plain" });
    res.end(data);
  });
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    const chunks = [];
    req.on("data", (c) => chunks.push(c));
    req.on("end", () => {
      try {
        resolve(JSON.parse(Buffer.concat(chunks).toString("utf8") || "{}"));
      } catch (err) {
        reject(err);
      }
    });
    req.on("error", reject);
  });
}

const server = http.createServer(async (req, res) => {
  const url = new URL(req.url, "http://127.0.0.1");

  if (req.method === "POST" && url.pathname === "/api/run") {
    let body;
    try {
      body = await readBody(req);
    } catch {
      send(res, 400, { error: "invalid JSON" });
      return;
    }

    res.writeHead(200, {
      "Content-Type": "text/event-stream; charset=utf-8",
      "Cache-Control": "no-cache",
      Connection: "keep-alive",
    });

    const writeEvent = (event, data) => {
      res.write(`event: ${event}\n`);
      res.write(`data: ${JSON.stringify(data)}\n\n`);
    };

    try {
      const result = await run({
        missed: body.missed,
        er: body.er,
        meds: body.meds,
        age: body.age,
        onLog: (text) => writeEvent("log", { text }),
      });
      writeEvent("result", result);
    } catch (err) {
      writeEvent("error", {
        error: err.message,
        detail: [err.stderr, err.stdout].filter(Boolean).join("\n").slice(-4000),
      });
    }
    res.end();
    return;
  }

  if (req.method === "GET") {
    serveStatic(req, res);
    return;
  }

  send(res, 405, { error: "method not allowed" });
});

server.listen(PORT, "127.0.0.1", () => {
  console.log(`Ward → http://127.0.0.1:${PORT}`);
  console.log('fog.run({ inputs: { missed, er, meds, age }, circuit: "ward" })');
});
