# Ward

VA outreach after a missed appointment. The clinic encrypts four features; a
vendor model scores them on Fog without ever seeing the chart.

```js
const result = await fog.run({
  inputs: { missed: 2, er: 1, meds: 5, age: 68 },
  circuit: "ward",
})
```

**Model (on Fog):** `score = 3×missed + 4×ER + 1×meds + 0.05×age`  
**After decrypt (JS):** `score ≥ 12` → schedule callback, else routine.

| Piece | Path |
|---|---|
| JS UI + facade | `js-apps/ward/` |
| Native circuit | `examples/ward/` → `ward_client`, `ward_server`, `ward_decrypt` |

```bash
cmake --build build --target ward_client ward_server ward_decrypt -j
cd js-apps/ward && npm start
# open http://127.0.0.1:4174
```

Keys reuse in `js-apps/ward/.data` after the first run.
