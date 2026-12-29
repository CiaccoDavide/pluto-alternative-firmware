// The firmware menu in the header. It opens and closes without this script; here it also closes by itself.
const menu = document.querySelector("header details");
addEventListener("pointerdown", (e) => { if (!menu.contains(e.target)) menu.open = false; });
menu.addEventListener("keydown", (e) => { if (e.key === "Escape" && menu.open) { menu.open = false; menu.querySelector("summary").focus(); e.stopPropagation(); } });
menu.addEventListener("focusout", (e) => { if (e.relatedTarget && !menu.contains(e.relatedTarget)) menu.open = false; });
menu.addEventListener("click", (e) => { if (e.target.closest("a")) menu.open = false; }); // also for links to a place on this page
