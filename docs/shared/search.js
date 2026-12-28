/* ==========================================================================
   Build a Professional 3D Game Engine — search
   ==========================================================================
   Loaded by course.js the first time a reader asks for it (the Search button,
   "/", or Ctrl/Cmd-K), together with search-index.js — so a page nobody
   searches from never pays for either.

   Everything runs in the page: no server, no request, nothing sent anywhere,
   and it works from a folder opened by double-clicking. The index is written by
   docs/_template/build-search-index.py, which explains its format.
   ========================================================================== */

(function () {
  "use strict";

  var index = window.COURSE_SEARCH;
  var LIMIT = 40;          // more than this and the query is the problem

  /* ---- The index, unpacked once ------------------------------------------- */
  var words = [], lists = [];
  if (index) {
    index.terms.split("\n").forEach(function (line) {
      var cut = line.indexOf(" ");
      words.push(line.slice(0, cut));
      lists.push(line.slice(cut + 1));
    });
  }

  function sectionsWith(i) {
    var at = -1;
    return lists[i].split(",").map(function (gap) { return (at += parseInt(gap, 16)); });
  }

  /* The words are sorted, so every word with a given prefix is one run. */
  function firstAtOrAfter(prefix) {
    var lo = 0, hi = words.length;
    while (lo < hi) {
      var mid = (lo + hi) >> 1;
      if (words[mid] < prefix) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
  }

  /* section id -> score, for one query word. Rare words are worth more than
     common ones, and a whole word more than the start of a longer one. */
  function scoresFor(query) {
    var scores = {}, total = index.sections.length;
    for (var i = firstAtOrAfter(query); i < words.length && words[i].indexOf(query) === 0; i++) {
      var ids = sectionsWith(i);
      var worth = Math.log(1 + total / ids.length) * (words[i] === query ? 1 : 0.6);
      ids.forEach(function (id) { scores[id] = Math.max(scores[id] || 0, worth); });
    }
    return scores;
  }

  function search(text) {
    var asked = text.toLowerCase().match(/[a-z_][a-z0-9_]*|\d+\.\d+b?/g) || [];
    var useful = [], common = [];
    asked.forEach(function (w) {
      if (/^\d/.test(w)) { useful.push({ word: w, scores: null }); return; }
      if (w.length < 2) { return; }
      // A word in a quarter of the course ("engine") was never indexed, and must
      // not empty the results. A word in none of it should.
      if (index.common.indexOf(w) >= 0) { common.push(w); return; }
      useful.push({ word: w, scores: scoresFor(w) });
    });
    if (!useful.length) { return { hits: [], ignored: common }; }

    var hits = [];
    index.sections.forEach(function (section, id) {
      var page = index.pages[section[0]];
      var heading = section[2].toLowerCase(), title = page[2].toLowerCase();
      var score = 0;
      for (var i = 0; i < useful.length; i++) {
        var u = useful[i], got = 0;
        if (!u.scores) { got = page[1] === u.word ? 20 : 0; }          // "8.5"
        else {
          got = u.scores[id] || 0;
          if (heading.indexOf(u.word) >= 0) { got += 8; }
          if (title.indexOf(u.word) >= 0) { got += section[1] || section[2] ? 2 : 9; }
        }
        if (!got) { return; }                                          // every word, or no hit
        score += got;
      }
      hits.push({ id: id, score: score });
    });
    hits.sort(function (a, b) { return b.score - a.score || a.id - b.id; });
    return { hits: hits, ignored: common };
  }

  /* ---- The dialog ---------------------------------------------------------- */
  var dialog = document.createElement("dialog");
  dialog.className = "search";
  dialog.setAttribute("aria-label", "Search the course");
  dialog.innerHTML =
    '<form method="dialog" class="search-bar">' +
    '<label class="search-label" for="search-input">Search the course</label>' +
    '<input id="search-input" type="search" autocomplete="off" spellcheck="false" ' +
    'placeholder="depth bias, inertia tensor, 8.5…">' +
    '<button class="theme-toggle" value="close">Close</button></form>' +
    '<p class="search-status" role="status"></p><ol class="search-results"></ol>';
  document.body.appendChild(dialog);
  var input = dialog.querySelector("input");
  var status = dialog.querySelector(".search-status");
  var results = dialog.querySelector("ol");

  function show() {
    results.textContent = "";
    if (!index) { status.textContent = "The search index did not load."; return; }
    if (!input.value.trim()) { status.textContent = ""; return; }

    var found = search(input.value), n = found.hits.length;
    status.textContent =
      (n === 0 ? "Nothing found. Every word has to appear in the same section."
        : n === 1 ? "1 section" : n + " sections" + (n > LIMIT ? ", best " + LIMIT + " shown" : "")) +
      (found.ignored.length ? " (ignored, too common: " + found.ignored.join(", ") + ")" : "");

    found.hits.slice(0, LIMIT).forEach(function (hit) {
      var section = index.sections[hit.id], page = index.pages[section[0]];
      var link = document.createElement("a");
      link.href = window.COURSE_BASE + page[0] + (section[1] ? "#sec-" + section[1] : "");
      var head = document.createElement("span");
      head.className = "search-title";
      head.textContent = section[2] || page[2];
      var where = document.createElement("span");
      where.className = "search-where";
      where.textContent = (page[1] ? page[1] + " " : "") + page[2] +
                          (section[1] ? " · §" + section[1] : "");
      link.appendChild(head);
      link.appendChild(where);
      var row = document.createElement("li");
      row.appendChild(link);
      results.appendChild(row);
    });
  }

  input.addEventListener("input", show);

  // A result on the page already open only moves the hash, so close by hand.
  results.addEventListener("click", function (e) {
    if (e.target.closest("a")) { dialog.close(); }
  });
  // A click on the backdrop lands on the dialog itself.
  dialog.addEventListener("click", function (e) { if (e.target === dialog) { dialog.close(); } });

  dialog.addEventListener("keydown", function (e) {
    var links = Array.prototype.slice.call(results.querySelectorAll("a"));
    var at = links.indexOf(document.activeElement);
    if (e.key === "ArrowDown" && links.length) {
      e.preventDefault();
      links[Math.min(at + 1, links.length - 1)].focus();
    } else if (e.key === "ArrowUp" && at >= 0) {
      e.preventDefault();
      if (at === 0) { input.focus(); } else { links[at - 1].focus(); }
    } else if (e.key === "Enter" && document.activeElement === input) {
      e.preventDefault();                       // the form's default would close the dialog
      if (links.length) { links[0].click(); }
    }
  });

  window.COURSE_OPEN_SEARCH = function () {
    if (!dialog.open) { dialog.showModal(); }
    input.focus();
    input.select();
  };
  window.COURSE_OPEN_SEARCH();
})();
