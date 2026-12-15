const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

const source = fs.readFileSync(
  "applications/scaleprinter/ct_application_binding.h",
  "utf8"
);
const line = source.split("\n").find((value) =>
  value.includes("const requestButton=document.getElementById('profile-scale-read-button')")
);
assert.ok(line, "profile page REQUEST button script must exist");
const match = line.match(/html \+= ("<script>.*<\\/script>");$/);
assert.ok(match, "profile page script must remain a valid C++ string literal");
const htmlScript = JSON.parse(match[1]);
const script = htmlScript.slice("<script>".length, -"</script>".length);

assert.match(source, /id='profile-scale-read-button'/,
  "profile page must render its own REQUEST read button");
assert.match(source, /id='profile-request-weight'/,
  "profile page must provide a weight result element");
assert.match(script, /requestState===4/,
  "profile page must detect a completed REQUEST response");
assert.match(script, /requestState===5/,
  "profile page must report REQUEST timeout");
assert.match(script, /requestState===6/,
  "profile page must report REQUEST protocol errors");
assert.doesNotMatch(
  source.match(/html \+= ("<script>.*const edit=document.getElementById\('profile-edit-form'\).*<\\/script>");$/)?.[1] || "",
  /data-profile-action='scale-read'/,
  "REQUEST read must not use the generic profile action handler that reloads the page"
);

(async () => {
  const button = { disabled: false, listener: null,
    addEventListener: (_event, callback) => { button.listener = callback; } };
  const status = { textContent: "" };
  const weight = { textContent: "— кг" };
  const elements = {
    "profile-scale-read-button": button,
    "profile-request-status": status,
    "profile-request-weight": weight
  };
  let pollCount = 0;
  const context = {
    document: {
      getElementById: (id) => elements[id] || null,
      addEventListener: () => {}
    },
    fetch: async (url, options) => {
      if (url === "/application/action") {
        assert.equal(options.method, "POST");
        assert.match(options.body.toString(), /scale-read/);
        return { ok: true, json: async () => ({ ok: true, sequence: 7 }) };
      }
      assert.equal(url, "/application/weight-status");
      pollCount += 1;
      return {
        ok: true,
        json: async () => ({
          ok: true, uart: true, valid: true, stable: true,
          weight: 12.3456, requestMode: true, requestState: 4
        })
      };
    },
    setTimeout: (callback) => { callback(); return 1; }
  };
  vm.runInNewContext(script, context);
  assert.equal(typeof button.listener, "function");
  await button.listener();
  assert.equal(pollCount, 1);
  assert.equal(weight.textContent, "12.3456 кг");
  assert.equal(status.textContent, "Вес получен");
  assert.equal(button.disabled, false);
  process.stdout.write("Profile REQUEST button tests: PASS\\n");
})().catch((error) => {
  process.stderr.write(String(error.stack || error) + "\\n");
  process.exitCode = 1;
});
