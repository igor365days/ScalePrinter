const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(
  "applications/scaleprinter/ct_application_binding.h",
  "utf8"
);
const line = source.split("\n").find((value) =>
  value.includes("async function refreshWeight()")
);
assert.ok(line, "live weight refresh script must exist");

const match = line.match(/html \+= ("<script>.*<\\/script>");$/);
assert.ok(match, "live weight script must remain a single valid C++ string literal");
const htmlScript = JSON.parse(match[1]);
const script = htmlScript.slice("<script>".length, -"</script>".length);

async function execute(fetchImpl) {
  const elements = {
    "live-weight": { textContent: "— кг" },
    "live-weight-status": { textContent: "" }
  };
  let scheduledCallback = null;
  let scheduledDelay = 0;
  let requestOptions = null;

  const context = {
    document: {
      getElementById: (id) => elements[id],
      addEventListener: () => {}
    },
    fetch: async (url, options) => {
      requestOptions = options;
      return fetchImpl(url, options);
    },
    setTimeout: (callback, delay) => {
      scheduledCallback = callback;
      scheduledDelay = delay;
      return 1;
    },
    AbortSignal: {
      timeout: (milliseconds) => {
        assert.equal(milliseconds, 5000);
        return { boundedRequest: true };
      }
    }
  };

  vm.runInNewContext(script, context);
  for (let i = 0; i < 8; i += 1) await Promise.resolve();

  return { elements, scheduledCallback, scheduledDelay, requestOptions };
}

(async () => {
  const success = await execute(async (_url, options) => {
    assert.equal(options.cache, "no-store");
    assert.equal(options.credentials, "same-origin");
    assert.equal(options.signal.boundedRequest, true);
    return {
      status: 200,
      ok: true,
      redirected: false,
      headers: { get: () => "application/json; charset=UTF-8" },
      json: async () => ({
        ok: true,
        uart: true,
        valid: true,
        stable: true,
        weight: 12.3456
      })
    };
  });

  assert.equal(success.elements["live-weight"].textContent, "12.3456 кг");
  assert.equal(success.elements["live-weight-status"].textContent, "Стабильное показание");
  assert.equal(typeof success.scheduledCallback, "function");
  assert.equal(success.scheduledDelay, 1000);

  const failed = await execute(async () => {
    throw new Error("simulated request timeout");
  });
  assert.equal(failed.elements["live-weight"].textContent, "— кг");
  assert.equal(failed.elements["live-weight-status"].textContent, "Нет сетевого ответа от контроллера");
  assert.equal(typeof failed.scheduledCallback, "function");
  assert.equal(failed.scheduledDelay, 1000);
  assert.equal(failed.requestOptions.signal.boundedRequest, true);

  process.stdout.write("Live weight UI tests: PASS\\n");
})().catch((error) => {
  process.stderr.write(String(error.stack || error) + "\\n");
  process.exitCode = 1;
});
