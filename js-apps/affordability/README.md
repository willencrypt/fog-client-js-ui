# Threshold

A landlord pre-qual page that should feel like JavaScript:

```js
const result = await fog.run({
  inputs: { income: 92000, rent: 3100 },
  circuit: "affordability",
})
```

`js-apps/affordability/lib/fog.js` is that function. It shells out to the native
client / `fog submit` / decrypt split. The browser never sees ring
dimension, traces, or `--hollow`.

The C++ circuit still lives in `examples/affordability/` and builds into
`build/examples/afford_*`.

- Salary is annual. Rent is monthly. Fog computes `(rent * 12) / income`.
- The 30% pass/fail cut happens after decrypt, in JS.
- Keys are reused in `js-apps/affordability/.data` after the first run.

```bash
# from the niobium-client repo root, after a Release build
cmake --build build --target afford_client afford_server afford_decrypt -j
cd js-apps/affordability && npm start
# open http://127.0.0.1:4173
```
