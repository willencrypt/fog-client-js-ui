const form = document.getElementById("form");
const submit = document.getElementById("submit");
const statusEl = document.getElementById("status");
const logEl = document.getElementById("log");
const resultEl = document.getElementById("result");
const verdictEl = document.getElementById("verdict");
const scoreEl = document.getElementById("score");
const noteEl = document.getElementById("note");
const landlordEl = document.getElementById("landlord");

function show(el, on = true) {
  el.hidden = !on;
}

function pct(score) {
  return `${(score * 100).toFixed(1)}%`;
}

form.addEventListener("submit", async (event) => {
  event.preventDefault();
  submit.disabled = true;
  show(resultEl, false);
  show(statusEl, true);
  show(logEl, true);
  statusEl.textContent = "Encrypting on this machine, then scoring on Fog…";
  logEl.textContent = "";

  const payload = {
    income: Number(document.getElementById("income").value),
    rent: Number(document.getElementById("rent").value),
  };

  try {
    const response = await fetch("/api/run", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload),
    });

    const reader = response.body.getReader();
    const decoder = new TextDecoder();
    let buffer = "";
    let result = null;
    let error = null;

    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      buffer += decoder.decode(value, { stream: true });
      const parts = buffer.split("\n\n");
      buffer = parts.pop() || "";
      for (const part of parts) {
        const eventName = (part.match(/^event: (.+)$/m) || [])[1];
        const dataLine = (part.match(/^data: (.+)$/m) || [])[1];
        if (!eventName || !dataLine) continue;
        const data = JSON.parse(dataLine);
        if (eventName === "log") {
          logEl.textContent += data.text;
          logEl.scrollTop = logEl.scrollHeight;
        } else if (eventName === "result") {
          result = data;
        } else if (eventName === "error") {
          error = data;
        }
      }
    }

    if (error) throw new Error(error.error + (error.detail ? `\n\n${error.detail}` : ""));
    if (!result) throw new Error("Fog finished without a result");

    resultEl.classList.toggle("pass", result.pass);
    resultEl.classList.toggle("fail", !result.pass);
    verdictEl.textContent = result.pass ? "Clears the 30% bar" : "Over the 30% bar";
    scoreEl.textContent = pct(result.score);
    noteEl.textContent = `Rent is ${pct(result.score)} of salary.`;
    landlordEl.textContent = result.pass
      ? `Pass is the only thing a landlord would see — not $${payload.income.toLocaleString("en-US")}.`
      : "Fail is the only thing a landlord would see.";
    show(resultEl, true);
    statusEl.textContent = "Done. Score decrypted locally.";
  } catch (err) {
    statusEl.textContent = err.message;
  } finally {
    submit.disabled = false;
  }
});
