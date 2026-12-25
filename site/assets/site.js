// Pulka's website (site/README.md): a game's way on the home page, and the
// documentation's search, larger screenshots and copy buttons. The header that
// follows the page is boreale-site's chrome.js; its two menus open with its
// boreale.js, and the language (kept from the menu, a first visit in the
// browser's, the page not found's text) is its lang.js.
'use strict';

(function () {
  // A game's way (site.css's .way): where there is room, one console whose
  // screen is the chosen step's, each step's name a button. Nothing moves by
  // itself.
  const way = document.querySelector('.way');
  if (way) {
    const wide = matchMedia('(min-width: 47.5em)');
    const steps = [...way.children];
    const names = steps.map((step) => step.querySelector('h3').textContent);
    const buttons = [];
    const choose = (at) => steps.forEach((step, i) => {
      step.classList.toggle('on', i === at);
      buttons[i]?.setAttribute('aria-pressed', String(i === at));
    });
    const lay = () => {
      way.classList.toggle('live', wide.matches);
      steps.forEach((step, i) => {
        const title = step.querySelector('h3');
        if (!wide.matches) { title.textContent = names[i]; return; }
        const button = document.createElement('button');
        button.type = 'button';
        button.textContent = names[i];
        button.addEventListener('click', () => choose(i));
        buttons[i] = button;
        title.replaceChildren(button);
      });
      choose(Math.max(0, steps.findIndex((step) => step.classList.contains('on'))));
    };
    wide.addEventListener('change', lay);
    lay();
  }

  // A table wider than its column, a phone's row of steps: what scrolls on its
  // own is reachable with the keyboard (Tab, then the arrows) while it does.
  const tables = [...document.querySelectorAll('.table, .way')];
  const scrollable = () => {
    for (const t of tables) {
      if (t.scrollWidth > t.clientWidth + 1) t.tabIndex = 0;
      else t.removeAttribute('tabindex');
    }
  };
  if (tables.length) {
    addEventListener('resize', scrollable);
    scrollable();
  }

  // What the simulator downloads, on its buttons: "· 4 MB" in the page's
  // language (build_site.py's simulator_size()).
  for (const size of document.querySelectorAll('.size[data-bytes]')) {
    try {
      const mb = Math.max(1, Math.round(Number(size.dataset.bytes) / 1e6));
      size.textContent = `· ${new Intl.NumberFormat(document.documentElement.lang, { style: 'unit', unit: 'megabyte' }).format(mb)}`;
    } catch { /* no size then */ }
  }

  // Dates (a release's) as the page's language writes them.
  for (const time of document.querySelectorAll('time[datetime]')) {
    const date = new Date(`${time.dateTime}T12:00:00`);
    if (!Number.isNaN(date.getTime())) {
      try {
        time.textContent = new Intl.DateTimeFormat(document.documentElement.lang, { dateStyle: 'long' }).format(date);
      } catch { /* the ISO date stays */ }
    }
  }

  // A link to a question or an older release opens it; a translated page's
  // section answers to its English anchor too (data-en: the app's links).
  const reveal = () => {
    let target = null, english = false;
    try {
      const id = location.hash ? decodeURIComponent(location.hash.slice(1)) : '';
      target = id ? document.getElementById(id) : null;
      if (id && !target) {
        target = document.querySelector(`[data-en="${CSS.escape(id)}"]`);
        english = !!target;
      }
    } catch { /* a bad address */ }
    const folded = target?.closest('details');
    const opened = folded && !folded.open;
    if (opened) folded.open = true;
    if (opened || english) target.scrollIntoView();
  };
  addEventListener('hashchange', reveal);
  reveal();

  // The documentation's screenshots, larger: the others of
  // its row with the arrows or a swipe, down or Esc to close.
  const box = document.querySelector('.lightbox');
  if (box && typeof box.showModal === 'function') {
    const big = box.querySelector('img');
    const caption = box.querySelector('figcaption');
    const back = box.querySelector('.lightbox-prev');
    const forward = box.querySelector('.lightbox-next');
    let group = [];
    let at = 0;
    const show = () => {
      const figure = group[at];
      const img = figure.querySelector('img');
      big.src = img.currentSrc || img.src;
      big.alt = img.alt;
      caption.textContent = figure.querySelector('figcaption')?.textContent || '';
      back.hidden = at === 0;
      forward.hidden = at === group.length - 1;
    };
    const step = (by) => { if (group[at + by]) { at += by; show(); } };
    const open = (figure) => {
      group = [...figure.parentElement.children];
      at = group.indexOf(figure);
      show();
      box.showModal();
    };
    document.addEventListener('click', (e) => {
      const figure = e.target.closest('.shots figure');
      if (!figure || !e.target.closest('img')) return;
      open(figure);
    });
    // They are not links: a key opens them too.
    for (const img of document.querySelectorAll('.shots img')) {
      img.tabIndex = 0;
      img.setAttribute('role', 'button');
      img.addEventListener('keydown', (e) => {
        if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); open(img.closest('figure')); }
      });
    }
    back.addEventListener('click', () => step(-1));
    forward.addEventListener('click', () => step(1));
    box.querySelector('.lightbox-close').addEventListener('click', () => box.close());
    // A touch beside the screenshot closes it.
    box.addEventListener('click', (e) => { if (e.target === box || e.target.tagName === 'FIGURE') box.close(); });
    box.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowLeft') step(-1);
      if (e.key === 'ArrowRight') step(1);
    });
    let touch = null;
    box.addEventListener('touchstart', (e) => { touch = e.touches.length === 1 ? e.touches[0] : null; }, { passive: true });
    box.addEventListener('touchend', (e) => {
      if (!touch) return;
      const dx = e.changedTouches[0].clientX - touch.clientX;
      const dy = e.changedTouches[0].clientY - touch.clientY;
      touch = null;
      if (Math.abs(dx) > 50 && Math.abs(dx) > Math.abs(dy)) step(dx < 0 ? 1 : -1);
      else if (dy > 80) box.close();
    });
  }

  // A copy button on each block of code (a path, a config.json).
  const prose = document.querySelector('.prose[data-copy]');
  if (prose && navigator.clipboard) {
    for (const pre of prose.querySelectorAll('pre')) {
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'copy';
      button.textContent = prose.dataset.copy;
      button.addEventListener('click', () => {
        navigator.clipboard.writeText(pre.querySelector('code')?.textContent ?? pre.textContent).then(() => {
          window.borealeCount?.('copy', pre.closest('[id]')?.id);
          button.textContent = prose.dataset.copied;
          setTimeout(() => { button.textContent = prose.dataset.copy; }, 1500);
        }, () => {});
      });
      pre.classList.add('has-copy');
      pre.append(button);
    }
  }

  // Printed: every folded part open (the questions, a page's details).
  addEventListener('beforeprint', () => {
    for (const d of document.querySelectorAll('details:not(.toc-mobile)')) d.open = true;
  });

  // The changelog: what changed since the version typed (a console's), the
  // releases after it shown and open, the others hidden.
  const since = document.querySelector('.since');
  if (since) {
    const field = since.querySelector('input');
    const result = since.querySelector('.since-result');
    const parse = (v) => (/^\s*v?(\d{1,3})(?:\.(\d{1,3}))?(?:\.(\d{1,3}))?\s*$/i.exec(v) || []).slice(1).map((n) => Number(n || 0));
    const order = ([a, b, c]) => a * 1e6 + b * 1e3 + c;
    const releases = [...document.querySelectorAll('[data-version]')];
    const older = document.getElementById('older');
    const latest = Math.max(...releases.map((r) => order(parse(r.dataset.version))));
    field.addEventListener('input', () => {
      const v = parse(field.value);
      const known = v.length && order(v) <= latest;
      let after = 0;
      for (const r of releases) {
        const newer = !known || order(parse(r.dataset.version)) > order(v);
        r.hidden = !newer;
        if (newer && known) after++;
        if (r.tagName === 'DETAILS') r.open = Boolean(known && newer);
      }
      if (older) older.hidden = Boolean(known) && !releases.some((r) => r.tagName === 'DETAILS' && !r.hidden);
      result.textContent = !field.value.trim() ? '' : !known ? since.dataset.unknown
        : after ? since.dataset.many.replace('{n}', after) : since.dataset.latest;
    });
    // Counted once chosen (umami.js): the version, when it is one of ours.
    field.addEventListener('change', () => {
      const v = parse(field.value);
      if (v.length && order(v) <= latest) window.borealeCount?.('since', v.join('.'));
    });
    since.hidden = false;
  }

  // On a phone, the documentation's pages are a row to scroll: this one in view.
  const current = document.querySelector('.doc-nav [aria-current]');
  const pages = current?.closest('.doc-list');
  if (pages && pages.scrollWidth > pages.clientWidth) {
    pages.scrollLeft = current.offsetLeft - (pages.clientWidth - current.offsetWidth) / 2;
  }

  // The documentation's search: docs/search.json (the language's pages, a
  // section an entry), fetched on the first key. Every word typed must be in
  // the section; one in its heading counts more.
  const search = document.querySelector('.doc-search');
  if (search) {
    const input = search.querySelector('input');
    const list = search.querySelector('.doc-results');
    const indexUrl = new URL(input.dataset.index, location.href);
    let index = null;
    const fold = (s) => s.toLowerCase().normalize('NFD').replace(/[\u0300-\u036f]/g, '');
    // A text with the words found in it marked, accents or not.
    const marked = (tag, text, words) => {
      const el = document.createElement(tag);
      let folded = '';
      const from = [];
      for (let i = 0; i < text.length; i++) {
        const f = fold(text[i]);
        folded += f;
        for (let k = 0; k < f.length; k++) from.push(i);
      }
      const spans = [];
      for (const w of words) {
        for (let at = folded.indexOf(w); at >= 0; at = folded.indexOf(w, at + w.length)) {
          spans.push([from[at], from[at + w.length - 1] + 1]);
        }
      }
      spans.sort((a, b) => a[0] - b[0]);
      let done = 0;
      for (const [start, end] of spans) {
        if (start < done) continue;
        el.append(text.slice(done, start));
        const m = document.createElement('mark');
        m.textContent = text.slice(start, end);
        el.append(m);
        done = end;
      }
      el.append(text.slice(done));
      return el;
    };
    const show = () => {
      const words = fold(input.value).split(/\s+/).filter(Boolean);
      list.replaceChildren();
      list.hidden = !words.length || !index;
      if (list.hidden) return;
      const hits = [];
      for (const e of index) {
        const heading = fold(`${e.p} ${e.h}`);
        const text = fold(e.t);
        if (!words.every((w) => heading.includes(w) || text.includes(w))) continue;
        hits.push([words.reduce((n, w) => n + (heading.includes(w) ? 3 : 1), 0), e, text.indexOf(words[0])]);
      }
      input.dataset.audienceFound = hits.length;
      hits.sort((a, b) => b[0] - a[0]);
      for (const [, e, at] of hits.slice(0, 8)) {
        const a = document.createElement('a');
        a.href = new URL(`../${e.u}`, indexUrl).href;
        const title = marked('strong', e.h ? `${e.p} › ${e.h}` : e.p, words);
        const from = Math.max(0, at - 40);
        const extract = marked('span', (from ? '…' : '') + e.t.slice(from, from + 120) + '…', words);
        a.append(title, extract);
        const li = document.createElement('li');
        li.append(a);
        list.append(li);
      }
      if (!hits.length) {
        const li = document.createElement('li');
        li.className = 'none';
        li.textContent = input.dataset.none;
        list.append(li);
      }
    };
    input.addEventListener('input', () => {
      if (index) return show();
      fetch(indexUrl).then((r) => r.json()).then((data) => { index = data; show(); }).catch(() => {});
    });
    input.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') { input.value = ''; show(); }
      if (e.key === 'Enter') list.querySelector('a')?.click();
      if (e.key === 'ArrowDown') { e.preventDefault(); list.querySelector('a')?.focus(); }
    });
    // Up and down through the results, back to the box from the first.
    list.addEventListener('keydown', (e) => {
      const links = [...list.querySelectorAll('a')];
      const i = links.indexOf(document.activeElement);
      if (i < 0) return;
      if (e.key === 'ArrowDown' && links[i + 1]) { e.preventDefault(); links[i + 1].focus(); }
      if (e.key === 'ArrowUp') { e.preventDefault(); (links[i - 1] || input).focus(); }
      if (e.key === 'Escape') { input.focus(); }
    });
    // Closed when one leaves it (a phone shows the results over the page).
    document.addEventListener('click', (e) => { if (!search.contains(e.target)) list.hidden = true; });
    input.addEventListener('focus', () => { if (input.value.trim() && index) show(); });
    // / searches, as on many sites, unless one is typing somewhere.
    document.addEventListener('keydown', (e) => {
      if (e.key !== '/' || e.metaKey || e.ctrlKey || e.altKey) return;
      if (e.target.closest('input, textarea, select, [contenteditable]')) return;
      e.preventDefault();
      input.focus();
    });
    search.hidden = false;
  }
})();
