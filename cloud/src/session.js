const NAME = "__Host-home_agent";
const TTL = 30 * 86400;
const KEY = /^[a-f0-9]{64}$/;
const hex = (bytes) =>
  Array.from(new Uint8Array(bytes), (b) =>
    b.toString(16).padStart(2, "0"),
  ).join("");
async function digest(token, secret) {
  return hex(
    await crypto.subtle.digest(
      "SHA-256",
      new TextEncoder().encode(secret + ":" + token),
    ),
  );
}
function cookie(request) {
  const matches = (request.headers.get("Cookie") || "")
    .split(";")
    .map((x) => x.trim())
    .filter((x) => x.startsWith(NAME + "="));
  if (matches.length !== 1) return null;
  const value = matches[0].slice(NAME.length + 1);
  return KEY.test(value) ? value : null;
}
export const sameOrigin = (request) =>
  request.headers.get("Origin") === new URL(request.url).origin;
const header = (value, age) =>
  NAME +
  "=" +
  value +
  "; Path=/; Max-Age=" +
  age +
  "; HttpOnly; Secure; SameSite=Strict";
export async function hasSession(request, env, now) {
  const value = cookie(request);
  if (!value) return false;
  const row = await env.DB.prepare(
    "SELECT expires_at FROM sessions WHERE digest=? AND expires_at>?",
  )
    .bind(await digest(value, env.PANEL_TOKEN), now)
    .first();
  return !!row;
}
export async function login(env, now) {
  const value = hex(crypto.getRandomValues(new Uint8Array(32)));
  await env.DB.batch([
    env.DB.prepare("DELETE FROM sessions WHERE expires_at<=?").bind(now),
    env.DB.prepare("INSERT INTO sessions(digest,expires_at) VALUES(?,?)").bind(
      await digest(value, env.PANEL_TOKEN),
      now + TTL * 1000,
    ),
  ]);
  return new Response(null, {
    status: 204,
    headers: { "Set-Cookie": header(value, TTL), "Cache-Control": "no-store" },
  });
}
export async function logout(request, env) {
  const value = cookie(request);
  if (value)
    await env.DB.prepare("DELETE FROM sessions WHERE digest=?")
      .bind(await digest(value, env.PANEL_TOKEN))
      .run();
  return new Response(null, {
    status: 204,
    headers: { "Set-Cookie": header("", 0), "Cache-Control": "no-store" },
  });
}
