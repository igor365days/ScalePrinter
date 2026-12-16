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
assert.match(source, /По стабилизации веса/,
  "profile editor must use a user-facing stabilization label");
assert.match(source, /По запросу/,
  "profile editor must use a user-facing request label");
assert.match(source, /input type='hidden' id='profile-framing' name='framing'/,
  "protocol framing must be hidden from ordinary profile editing");
assert.doesNotMatch(source, /<label>Формат кадра<\/label><select name='framing'>/,
  "profile editor must not expose the protocol framing selector");
assert.match(source, /requestOption.disabled=parser.value!=='0'/,
  "request mode must be unavailable for non-PR-II parsers");
assert.match(source, /framing.value=mode.value==='2'\?'3':\(parser.value==='0'\?'1':'2'\)/,
  "profile editor must automatically select a compatible frame format");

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


assert.ok(source.includes("<h2>Выбранные весы</h2>"),
  "selected scale details and editor must share one section");
assert.ok(!source.includes("Изменить выбранный профиль"),
  "separate selected profile editor heading must be removed");
assert.ok(source.includes("<label>Производитель</label><input name='manufacturer'"),
  "manufacturer must be editable in the selected scale section");
assert.ok(source.includes("<label>Модель</label><input name='model'"),
  "model must be editable in the selected scale section");
assert.ok(source.includes("<label>Режим работы</label><select id='profile-mode'"),
  "transmission mode must be editable in the selected scale section");
assert.ok(source.includes("<input type='hidden' name='baud'"),
  "non-user-facing UART settings must be preserved in profile update payload");
assert.ok(!source.includes("Диагностика последовательного интерфейса весов"),
  "the scale communication diagnostics block must be removed from the main page");
assert.ok(!/Received bytes:|Decoded weights:|Invalid frames:|Recent bytes \\(oldest first\\)/.test(source),
  "UART diagnostic counters and byte dump must not be rendered on the main page");
assert.ok(source.includes("id='live-weight'"),
  "the current weight display must remain on the main page");
