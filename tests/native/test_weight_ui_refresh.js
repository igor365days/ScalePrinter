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

const match = line.match(/html \+= ("<script>.*<\/script>");$/);
assert.ok(match, "live weight script must remain a single valid C++ string literal");
const htmlScript = JSON.parse(match[1]);
const script = htmlScript.slice("<script>".length, -"</script>".length);
assert.match(source, /id='scale-read-button'/,
  "request-mode profile must render a manual scale-read button");
assert.match(script, /action:'scale-read'/,
  "manual scale-read button must submit the existing APPLICATION action");
assert.match(script, /requestState===5/,
  "manual request UI must report the request timeout state");
assert.match(script, /requestState===6/,
  "manual request UI must report protocol errors");
assert.match(script, /timeoutPhase===1/,
  "manual request UI must distinguish missing ACK from missing response frame");
assert.match(script, /rxBytes/,
  "manual request UI must expose received-byte diagnostics after timeout");
assert.match(source, /По стабилизации веса/,
  "profile editor must use a user-facing stabilization label");
assert.match(source, /По запросу/,
  "profile editor must use a user-facing request label");
assert.match(source, /input type='hidden' id='profile-framing' name='framing'/,
  "protocol framing must be hidden from ordinary profile editing");
assert.doesNotMatch(source, /<label>Формат кадра<\/label><select name='framing'>/,
  "profile editor must not expose the protocol framing selector");
assert.match(source, /<input type='hidden' name='parser' value='/,
  "parser must be retained internally without a visible selector");
assert.doesNotMatch(source, /<label>Parser[^<]*<\/label><select name='parser'>/,
  "profile editor must not expose parser selection");
assert.doesNotMatch(source, /Parser:|Framing:/,
  "profile cards must not reveal internal parser or framing fields");
assert.doesNotMatch(source, /Формат обмена/,
  "profile editor must not mention internal frame-format concepts");
assert.match(source, /function updateAutomaticSettings\(\)/,
  "mode changes must resolve internal protocol settings automatically");
assert.match(source, /if\(mode.value==='2'\)\{parser.value='0';framing.value='3';\}/,
  "request mode must force the internal PR-II configuration");
assert.match(source, /framing.value=parser.value==='0'\?'1':'2'/,
  "stable mode must derive framing from the profile's internal parser");

async function execute(fetchImpl, triggerRequestTimeout = false) {
  const elements = {
    "live-weight": { textContent: "— кг" },
    "live-weight-status": { textContent: "" }
  };
  let retryCallback = null;
  let retryDelay = 0;
  let requestTimeoutCallback = null;
  let requestTimeoutDelay = 0;
  let clearedRequestTimeout = false;
  let requestSignal = null;

  const context = {
    document: {
      getElementById: (id) => elements[id],
      addEventListener: () => {}
    },
    fetch: async (url, options) => {
      requestSignal = options.signal;
      return fetchImpl(url, options);
    },
    setTimeout: (callback, delay) => {
      if (delay === 5000) {
        requestTimeoutCallback = callback;
        requestTimeoutDelay = delay;
        return "request-timeout";
      }
      retryCallback = callback;
      retryDelay = delay;
      return "retry";
    },
    clearTimeout: (handle) => {
      if (handle === "request-timeout") clearedRequestTimeout = true;
    },
    AbortController: class {
      constructor() {
        this.signal = {};
      }
      abort() {
        this.signal.aborted = true;
        if (this.signal.onabort) this.signal.onabort();
      }
    }
  };

  vm.runInNewContext(script, context);
  if (triggerRequestTimeout) requestTimeoutCallback();
  for (let i = 0; i < 8; i += 1) await Promise.resolve();

  return {
    elements,
    retryCallback,
    retryDelay,
    requestTimeoutCallback,
    requestTimeoutDelay,
    clearedRequestTimeout,
    requestSignal
  };
}

(async () => {
  const success = await execute(async (_url, options) => {
    assert.equal(options.cache, "no-store");
    assert.equal(options.credentials, "same-origin");
    assert.ok(options.signal);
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
  assert.equal(success.requestTimeoutDelay, 5000);
  assert.equal(success.clearedRequestTimeout, true);
  assert.equal(typeof success.retryCallback, "function");
  assert.equal(success.retryDelay, 1000);

  const timedOut = await execute(async (_url, options) =>
    new Promise((_resolve, reject) => {
      options.signal.onabort = () => reject(new Error("simulated request timeout"));
    }), true
  );
  assert.equal(timedOut.elements["live-weight"].textContent, "— кг");
  assert.equal(timedOut.elements["live-weight-status"].textContent, "Нет сетевого ответа от контроллера");
  assert.equal(typeof timedOut.retryCallback, "function");
  assert.equal(timedOut.retryDelay, 1000);
  assert.equal(timedOut.clearedRequestTimeout, true);

  process.stdout.write("Live weight UI tests: PASS\n");
})().catch((error) => {
  process.stderr.write(String(error.stack || error) + "\n");
  process.exitCode = 1;
});
