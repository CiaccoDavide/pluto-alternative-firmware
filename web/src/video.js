// Plays a YouTube video in the page. Nothing is loaded from YouTube before the visitor presses play; without this script the link opens YouTube.
for (const a of document.querySelectorAll("a.video")) {
  a.setAttribute("aria-label", a.dataset.title.replace(/^Watch/, "Play"));
  a.onclick = (e) => {
    if (e.ctrlKey || e.metaKey || e.shiftKey || e.altKey) return; // a new tab, as usual
    e.preventDefault();
    const f = document.createElement("iframe");
    f.src = `https://www.youtube-nocookie.com/embed/${new URL(a.href).pathname.slice(1)}?autoplay=1&rel=0`;
    f.title = a.dataset.title; f.allow = "autoplay; encrypted-media; fullscreen; picture-in-picture"; f.allowFullscreen = true;
    f.referrerPolicy = "strict-origin-when-cross-origin"; // the player refuses to start without it
    f.className = "video";
    a.replaceWith(f); f.focus();
  };
}
