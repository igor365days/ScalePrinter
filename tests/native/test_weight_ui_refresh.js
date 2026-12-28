const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(
  "applications/scaleprinter/ct_application_binding.h",
  "utf8"
);
const profileEditor = fs.readFileSync(
  "applications/scaleprinter/scale_profile_editor.h",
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
  "all profile modes must render a manual scale-read button");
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
const readHandler = script.slice(
  script.indexOf("const readButton=document.getElementById('scale-read-button')"),
  script.indexOf("document.addEventListener('click',async e=>")
);
assert.ok(readHandler.length > 0, "manual request handler must remain present");
assert.doesNotMatch(readHandler, /requestInProgress|readButton\\.disabled\\s*=\\s*true|setTimeout/, "manual read button has no lockout or response timeout");
assert.match(source, /commonLocalizationTranslate\("scaleprinter\.profile\.mode_stable_short"\)/,
  "profile editor must use a user-facing stabilization label");
assert.match(source, /commonLocalizationTranslate\("scaleprinter\.profile\.mode_request_short"\)/,
  "profile editor must use a user-facing request label");
for (const field of ["parser", "baud", "data", "parity", "stop", "flow", "framing"]) {
  assert.doesNotMatch(source, new RegExp("type='hidden'[^>]*name='" + field + "'"),
    "profile editor must not submit hidden protocol settings: " + field);
}
assert.doesNotMatch(source, /<label>Формат кадра<\/label><select name='framing'>/,
  "profile editor must not expose the protocol framing selector");
assert.doesNotMatch(source, /<label>Parser[^<]*<\/label><select name='parser'>/,
  "profile editor must not expose parser selection");
assert.doesNotMatch(source, /Parser:|Framing:/,
  "profile cards must not reveal internal parser or framing fields");
assert.doesNotMatch(source, /Формат обмена/,
  "profile editor must not mention internal frame-format concepts");
assert.ok(source.includes("send('profile-mode',edit.dataset.profileId+'|'+mode.value)"),
  "mode-only action must send only profile ID and selected mode");
assert.match(source, /scalePrinterHandledWeightCount = 0;/,
  "successful mode transition must reset stable-weight print deduplication");
assert.match(source, /scalePrinterPublishWeightSnapshot\(\);[\s\S]*commonReportApplicationState\(ApplicationLifecycleState::RUNNING, 0\);/,
  "new runtime snapshot must be published before mode transition success");
assert.match(profileEditor, /profileEditorSetMode/,
  "APPLICATION must resolve dependent protocol settings from mode");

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
    commonTranslateKey: (key) => ({
      "scaleprinter.weight.stable": "Стабильное показание",
      "scaleprinter.weight.network_error": "Нет сетевого ответа от контроллера"
    }[key] || key),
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


assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.section.selected_scale")'),
  "the approved four-section main application layout must be preserved");
assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.section.weight_print")'),
  "the approved weight and printing section must remain");
assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.profile.selected")'),
  "selected scale details and editor must share one section");
assert.ok(!source.includes("Изменить выбранный профиль"),
  "separate selected profile editor heading must be removed");
assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.profile.manufacturer")') && source.includes("<input name='manufacturer'"),
  "manufacturer must be editable in selected scale section");
assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.profile.model")') && source.includes("<input name='model'"),
  "model must be editable in selected scale section");
assert.ok(source.includes('commonLocalizationTranslate("scaleprinter.profile.mode")') && source.includes("<select id='profile-mode'"),
  "mode must be editable in selected scale section");
assert.ok(!source.includes("<input type='hidden' name='baud'"),
  "UART settings must not be browser-submitted as hidden form fields");
assert.ok(!source.includes("Проверка связи с весами"),
  "the scale communication diagnostics panel must be removed from profiles page");
assert.ok(!source.includes("profile-scale-read-button"),
  "the removed diagnostics panel must not leave an unused read button");
