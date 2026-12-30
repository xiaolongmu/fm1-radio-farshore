// SPDX-License-Identifier: MPL-2.0
(() => {
  const get = id => document.getElementById(id);
  const host = get("install-view");
  host.attachShadow({mode:"open"}).append(get("installer-content").content);
  const play = get("play-view");
  function select(install, focus = false) {
    if (get("play-tab").disabled) install = true;
    const active = install ? "install" : "play";
    if (play.hidden !== install) {
      play.hidden = install;
      host.hidden = !install;
      if (node && document.body.classList.contains("live")) {
        const ac = node.context;
        (install ? ac.suspend() : ac.resume()).catch(err => showAlert(err.message));
      }
      for (const tab of get("views").children) {
        const selected = tab.id === active + "-tab";
        tab.setAttribute("aria-selected", String(selected));
        tab.tabIndex = selected ? 0 : -1;
      }
    }
    if (focus) get(active + "-tab").focus();
    if (location.hash !== "#" + active) history.replaceState(null, "", "#" + active);
  }
  get("play-tab").onclick = () => select(false);
  get("install-tab").onclick = () => select(true);
  get("views").onkeydown = e => {
    if (!["ArrowLeft","ArrowRight","Home","End"].includes(e.key)) return;
    e.preventDefault();
    select(e.key === "End" || (e.key !== "Home" && !play.hidden), true);
  };
  const guide = get("manual-dialog");
  const openGuide = () => {
    if (guide.open || get("play-tab").disabled || host.shadowRoot.getElementById("review").open) return;
    guide.showModal();
    guide.querySelector("article").scrollTop = 0;
  };
  get("open-guide").onclick = openGuide;
  get("close-guide").onclick = () => guide.close();
  guide.addEventListener("close", () => {
    if (location.hash === "#manual") history.replaceState(null, "", play.hidden ? "#install" : "#play");
  });
  guide.addEventListener("click", e => {
    const link = e.target.closest('a[href^="#"]');
    if (!link) return;
    e.preventDefault();
    guide.querySelector(link.hash)?.scrollIntoView();
  });
  const route = () => {
    if (location.hash === "#manual") return openGuide();
    guide.close();
    select(location.hash === "#install");
  };
  addEventListener("hashchange", route);
  route();
})();
