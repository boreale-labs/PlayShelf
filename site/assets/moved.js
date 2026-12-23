// What earlier versions of the site kept in a visitor's browser, moved once
// and removed. In <head>, before boreale-site's lang.js, whose redirects read
// the language kept; a file of its own, for the pages' Content-Security-Policy
// runs no inline script.
(function () {
  try {
    // The language chosen, which lang.js keeps as "boreale-lang" (the menu's
    // data-lang: the folder, "en-US" for English): the old "pg-site-lang" was a
    // code ("fr-CA", "pt-BR", "en-US"). To delete after 2027-01-31.
    var old = localStorage.getItem('pg-site-lang');
    if (old !== null) {
      var code = old.toLowerCase();
      var known = ['en-us', 'fr', 'fr-ca', 'de', 'es', 'es-419', 'it', 'nl', 'pt', 'pt-br', 'ru', 'ja', 'ko',
        'zh-hans', 'zh-hant'];
      var folder = code === 'en' || code === 'en-us' ? 'en-US' : known.indexOf(code) >= 0 ? code : null;
      if (folder && localStorage.getItem('boreale-lang') === null) localStorage.setItem('boreale-lang', folder);
      localStorage.removeItem('pg-site-lang');
    }
    // The documentation's light reading: every page follows the visitor's
    // theme since. To delete after 2027-06-30.
    localStorage.removeItem('pulka-reading');
  } catch (e) { /* storage refused: nothing kept */ }
})();
