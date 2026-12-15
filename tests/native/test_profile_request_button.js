const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync("applications/scaleprinter/ct_application_binding.h", "utf8");
const applicationSource = fs.readFileSync("applications/scaleprinter/scaleprinter_application.h", "utf8");
const line = source.split("\n").find((value) =>
  value.includes("const requestButton=document.getElementById('profile-scale-read-button')")
);
assert.ok(line, "profile page REQUEST button script must exist");
const literalStart = line.indexOf('html += "');
const literalEnd = line.lastIndexOf('";');
assert.ok(literalStart >= 0 && literalEnd > literalStart,
  "profile page script must remain a valid C++ string literal");
const htmlScript = JSON.parse(line.slice(literalStart + "html += ".length, literalEnd + 1));
const script = htmlScript.slice("<script>".length, -"</script>".length);

assert.match(source, /id='profile-scale-read-button'/,
  "profile page must render its own REQUEST read button");
assert.match(source, /id='profile-request-weight'/,
  "profile page must provide a weight result element");
assert.match(source, /id='profile-request-log'/,
  "profile page must provide a bounded REQUEST protocol log");
assert.match(source, /requestDiagnostic/,
  "weight-status endpoint must publish the REQUEST trace");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("TX 05 n=%d"/,
  "REQUEST trace must record the actual initial UART write count");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("TX 11 n=%d"/,
  "REQUEST trace must record the actual follow-up UART write count");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("RX %02X"/,
  "REQUEST trace must record every byte actually read");
assert.match(applicationSource, /appendPRIIRequestDiagnostic\("ACK 06"/,
  "REQUEST trace must identify a validated ACK");
const profileAction = source.slice(
  source.indexOf("inline bool scalePrinterHandleWebActionCommand"),
  source.indexOf("inline bool appHandleWebAction")
);
assert.match(profileAction, /if \(!scaleprinter::startUart\(\)\)/,
  "successful profile save must reacquire UART even when it was not ready before the edit");
assert.match(profileAction, /ApplicationLifecycleState::FAULTED,[\s\S]*?scaleprinter::ERROR_UART_ACQUIRE/,
  "UART reacquisition failure must be reported and must not return success");
assert.match(script, /requestState===4/, "profile page must detect a completed REQUEST response");
assert.match(script, /requestState===5/, "profile page must report REQUEST timeout");
assert.match(script, /requestState===6/, "profile page must report REQUEST protocol errors");

(async () => {
  const button = { disabled: false, listener: null,
    addEventListener: (_event, callback) => { button.listener = callback; } };
  const status = { textContent: "" };
  const weight = { textContent: "— кг" };
  const log = { textContent: "", scrollTop: 0, scrollHeight: 0 };
  const elements = {
    "profile-scale-read-button": button,
    "profile-request-status": status,
    "profile-request-weight": weight,
    "profile-request-log": log
  };
  let pollCount = 0;
  const context = {
    URLSearchParams,
    document: { getElementById: (id) => elements[id] || null, addEventListener: () => {} },
    fetch: async (url, options) => {
      if (url === "/application/action") {
        assert.equal(options.method, "POST");
        assert.match(String(options.body), /scale-read/);
        return { ok: true, json: async () => ({ ok: true, sequence: 7 }) };
      }
      assert.equal(url, "/application/weight-status");
      pollCount += 1;
      return { ok: true, json: async () => ({
        ok: true, uart: true, valid: true, stable: true, weight: 12.3456,
        requestMode: true, requestState: 4,
        requestDiagnostic: "START t=10\\nTX 05 n=1\\nRX 06\\nACK 06\\nTX 11 n=1\\nRX 01"
      }) };
    },
    setTimeout: (callback) => { callback(); return 1; }
  };
  vm.runInNewContext(script, context);
  assert.equal(typeof button.listener, "function");
  await button.listener();
  assert.equal(pollCount, 1);
  assert.equal(weight.textContent, "12.3456 кг");
  assert.equal(status.textContent, "Вес получен");
  assert.match(log.textContent, /TX 05 n=1/);
  assert.match(log.textContent, /RX 06/);
  assert.match(log.textContent, /ACK 06/);
  assert.equal(button.disabled, false);
  process.stdout.write("Profile REQUEST button tests: PASS\n");
})().catch((error) => {
  process.stderr.write(String(error.stack || error) + "\n");
  process.exitCode = 1;
});
