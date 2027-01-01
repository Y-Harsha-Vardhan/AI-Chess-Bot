// Keeps a copy of the page so it opens without a connection. build.sh fills in
// VERSION, so every change to the page makes a new copy. A new copy takes over
// once all open tabs of the old one are closed, so versions never mix.

const CACHE = "strategos-VERSION";
const FILES = ["./", "index.html", "style.css", "clock.js", "app.js", "worker.js", "strategos.js", "strategos.wasm",
  "strategos-basic.js", "strategos-basic.wasm",
  "Titans.bin", "manifest.webmanifest", "icon-192.png", "icon-512.png"];

self.addEventListener("install", (event) => {
  // "no-cache" asks the server whether the browser's copy is current instead of trusting it.
  event.waitUntil(caches.open(CACHE).then((cache) =>
    cache.addAll(FILES.map((file) => new Request(file, { cache: "no-cache" })))));
});

self.addEventListener("activate", (event) => {
  event.waitUntil(caches.keys().then((names) =>
    Promise.all(names.filter((name) => name.startsWith("strategos-") && name !== CACHE).map((name) => caches.delete(name)))));
});

self.addEventListener("fetch", (event) => {
  const { request } = event;
  const fonts = /^https:\/\/fonts\.(googleapis|gstatic)\.com\//.test(request.url);
  if (request.method !== "GET" || (!fonts && !request.url.startsWith(self.registration.scope))) return;
  event.respondWith((async () => {
    const cache = await caches.open(CACHE);
    const kept = await cache.match(request, { ignoreSearch: !fonts });
    if (kept) return kept;
    const response = await fetch(request);
    if (fonts) cache.put(request, response.clone());
    return response;
  })());
});
