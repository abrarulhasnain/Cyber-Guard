/* ============================================================
   CyberGuard showcase — motion & interaction (no dependencies)
   ============================================================ */
(function () {
  'use strict';

  var reduced = window.matchMedia('(prefers-reduced-motion: reduce)').matches;

  /* ------------------------------------------------ loader */
  var loader = document.getElementById('loader');
  var loaderNum = document.getElementById('loaderNum');
  var loaderBar = document.getElementById('loaderBar');

  function runLoader() {
    if (!loader) return;
    var n = 0;
    var step = function () {
      n += Math.max(1, Math.round((100 - n) * 0.16));
      if (n > 100) n = 100;
      loaderNum.textContent = n < 10 ? '0' + n : '' + n;
      loaderBar.style.width = n + '%';
      if (n < 100) {
        setTimeout(step, 34);
      } else {
        setTimeout(function () {
          loader.classList.add('done');
          startReveals();
        }, 260);
      }
    };
    if (reduced) {
      loaderNum.textContent = '100';
      loaderBar.style.width = '100%';
      loader.classList.add('done');
      startReveals();
    } else {
      setTimeout(step, 120);
    }
  }

  /* ------------------------------------------------ word-split headings */
  function splitWords() {
    var nodes = document.querySelectorAll('[data-split]');
    nodes.forEach(function (el) {
      var walker = document.createTreeWalker(el, NodeFilter.SHOW_TEXT, null);
      var textNodes = [];
      while (walker.nextNode()) textNodes.push(walker.currentNode);

      textNodes.forEach(function (tn) {
        var parts = tn.nodeValue.split(/(\s+)/);
        var frag = document.createDocumentFragment();
        parts.forEach(function (part) {
          if (/^\s+$/.test(part) || part === '') {
            frag.appendChild(document.createTextNode(part));
          } else {
            var w = document.createElement('span');
            w.className = 'w';
            var inner = document.createElement('span');
            inner.textContent = part;
            w.appendChild(inner);
            frag.appendChild(w);
          }
        });
        tn.parentNode.replaceChild(frag, tn);
      });

      // stagger delays per word
      var inners = el.querySelectorAll('.w > span');
      inners.forEach(function (s, i) {
        s.style.transitionDelay = (i * 26) + 'ms';
      });
    });
  }

  /* ------------------------------------------------ reveal on scroll */
  var io = null;
  function startReveals() {
    var targets = document.querySelectorAll('[data-reveal], [data-split]');
    if (reduced || !('IntersectionObserver' in window)) {
      targets.forEach(function (t) { t.classList.add('in'); });
      return;
    }
    io = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (entry.isIntersecting) {
          var el = entry.target;
          var delay = parseInt(el.getAttribute('data-delay') || '0', 10);
          setTimeout(function () { el.classList.add('in'); }, delay);
          io.unobserve(el);
        }
      });
    }, { threshold: 0.12, rootMargin: '0px 0px -6% 0px' });
    targets.forEach(function (t) { io.observe(t); });
  }

  /* ------------------------------------------------ stat counters */
  function runCounters() {
    var counters = document.querySelectorAll('[data-count]');
    if (!('IntersectionObserver' in window)) {
      counters.forEach(function (c) { c.textContent = c.getAttribute('data-count'); });
      return;
    }
    var cio = new IntersectionObserver(function (entries) {
      entries.forEach(function (entry) {
        if (!entry.isIntersecting) return;
        var el = entry.target;
        var target = parseInt(el.getAttribute('data-count'), 10);
        cio.unobserve(el);
        if (reduced) { el.textContent = target; return; }
        var start = null;
        var dur = 1300;
        var tick = function (ts) {
          if (!start) start = ts;
          var p = Math.min(1, (ts - start) / dur);
          var eased = 1 - Math.pow(1 - p, 3);
          el.textContent = Math.round(target * eased);
          if (p < 1) requestAnimationFrame(tick);
        };
        requestAnimationFrame(tick);
      });
    }, { threshold: 0.5 });
    counters.forEach(function (c) { cio.observe(c); });
  }

  /* ------------------------------------------------ carousel */
  function initCarousel() {
    var slides = Array.prototype.slice.call(document.querySelectorAll('.slide'));
    if (!slides.length) return;
    var idx = 0;
    var count = document.getElementById('carCount');

    function show(i) {
      idx = (i + slides.length) % slides.length;
      slides.forEach(function (s, k) { s.classList.toggle('active', k === idx); });
      if (count) {
        count.textContent = ('0' + (idx + 1)).slice(-2) + ' / ' + ('0' + slides.length).slice(-2);
      }
    }
    var prev = document.getElementById('prevBtn');
    var next = document.getElementById('nextBtn');
    if (prev) prev.addEventListener('click', function () { show(idx - 1); });
    if (next) next.addEventListener('click', function () { show(idx + 1); });
    document.addEventListener('keydown', function (e) {
      if (e.key === 'ArrowLeft') show(idx - 1);
      if (e.key === 'ArrowRight') show(idx + 1);
    });
    show(0);
  }

  /* ------------------------------------------------ nav hide on scroll */
  function initNav() {
    var nav = document.getElementById('nav');
    if (!nav) return;
    var last = 0;
    window.addEventListener('scroll', function () {
      var y = window.scrollY;
      if (y > 140 && y > last) nav.classList.add('hidden');
      else nav.classList.remove('hidden');
      last = y;
    }, { passive: true });
  }

  /* ------------------------------------------------ scroll % footer */
  function initScrollPct() {
    var el = document.getElementById('scrollPct');
    if (!el) return;
    var update = function () {
      var max = document.documentElement.scrollHeight - window.innerHeight;
      var pct = max > 0 ? Math.round((window.scrollY / max) * 100) : 0;
      el.textContent = 'SCROLL ' + ('0' + pct).slice(-2) + '%';
    };
    window.addEventListener('scroll', update, { passive: true });
    update();
  }

  /* ------------------------------------------------ hero network canvas */
  function initCanvas() {
    var canvas = document.getElementById('netCanvas');
    if (!canvas || reduced) return;
    var ctx = canvas.getContext('2d');
    var dpr = Math.min(window.devicePixelRatio || 1, 2);
    var W = 0, H = 0;
    var nodes = [], links = [], packets = [];

    function resize() {
      var r = canvas.getBoundingClientRect();
      W = r.width; H = r.height;
      canvas.width = W * dpr;
      canvas.height = H * dpr;
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }

    function build() {
      nodes = [];
      links = [];
      packets = [];
      var count = Math.max(14, Math.round((W * H) / 52000));
      for (var i = 0; i < count; i++) {
        nodes.push({
          x: Math.random() * W,
          y: Math.random() * H,
          vx: (Math.random() - 0.5) * 0.16,
          vy: (Math.random() - 0.5) * 0.16,
          r: 1.6 + Math.random() * 2.2,
          pulse: 0,
          pulseT: 0
        });
      }
      for (var a = 0; a < nodes.length; a++) {
        for (var b = a + 1; b < nodes.length; b++) {
          var dx = nodes[a].x - nodes[b].x;
          var dy = nodes[a].y - nodes[b].y;
          var d = Math.sqrt(dx * dx + dy * dy);
          if (d < 190) links.push({ a: a, b: b, d: d });
        }
      }
      for (var p = 0; p < 7; p++) spawnPacket();
    }

    function spawnPacket() {
      if (!links.length) return;
      var l = links[Math.floor(Math.random() * links.length)];
      packets.push({ link: l, t: Math.random(), speed: 0.0022 + Math.random() * 0.0035, dir: Math.random() > 0.5 ? 1 : -1 });
    }

    function frame() {
      ctx.clearRect(0, 0, W, H);

      // links
      for (var i = 0; i < links.length; i++) {
        var A = nodes[links[i].a], B = nodes[links[i].b];
        ctx.strokeStyle = 'rgba(85, 214, 194, 0.10)';
        ctx.lineWidth = 1;
        ctx.beginPath();
        ctx.moveTo(A.x, A.y);
        ctx.lineTo(B.x, B.y);
        ctx.stroke();
      }

      // packets
      for (var p = packets.length - 1; p >= 0; p--) {
        var pk = packets[p];
        pk.t += pk.speed * pk.dir;
        if (pk.t > 1 || pk.t < 0) { packets.splice(p, 1); spawnPacket(); continue; }
        var Pa = nodes[pk.link.a], Pb = nodes[pk.link.b];
        var x = Pa.x + (Pb.x - Pa.x) * pk.t;
        var y = Pa.y + (Pb.y - Pa.y) * pk.t;
        ctx.fillStyle = 'rgba(85, 214, 194, 0.85)';
        ctx.beginPath();
        ctx.arc(x, y, 1.9, 0, Math.PI * 2);
        ctx.fill();
      }

      // nodes
      for (var n = 0; n < nodes.length; n++) {
        var nd = nodes[n];
        nd.x += nd.vx; nd.y += nd.vy;
        if (nd.x < -20) nd.x = W + 20;
        if (nd.x > W + 20) nd.x = -20;
        if (nd.y < -20) nd.y = H + 20;
        if (nd.y > H + 20) nd.y = -20;

        // occasional alert pulse
        nd.pulseT -= 0.016;
        if (nd.pulseT <= 0 && Math.random() < 0.0012) { nd.pulse = 1; nd.pulseT = 4 + Math.random() * 6; }
        if (nd.pulse > 0) nd.pulse -= 0.011;

        if (nd.pulse > 0) {
          ctx.strokeStyle = 'rgba(226, 87, 76, ' + (nd.pulse * 0.55) + ')';
          ctx.lineWidth = 1.4;
          ctx.beginPath();
          ctx.arc(nd.x, nd.y, nd.r + (1 - nd.pulse) * 26, 0, Math.PI * 2);
          ctx.stroke();
        }
        ctx.fillStyle = nd.pulse > 0 ? 'rgba(226, 87, 76, 0.95)' : 'rgba(85, 214, 194, 0.6)';
        ctx.beginPath();
        ctx.arc(nd.x, nd.y, nd.r, 0, Math.PI * 2);
        ctx.fill();
      }

      requestAnimationFrame(frame);
    }

    resize();
    build();
    window.addEventListener('resize', function () {
      resize();
      build();
    });
    requestAnimationFrame(frame);
  }

  /* ------------------------------------------------ boot */
  document.addEventListener('DOMContentLoaded', function () {
    splitWords();
    runCounters();
    initCarousel();
    initNav();
    initScrollPct();
    initCanvas();
    runLoader();
  });
})();
