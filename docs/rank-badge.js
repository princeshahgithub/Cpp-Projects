// #17
"use strict";
(function () {
  var jrvSource = (typeof window !== "undefined" && window.cppProjectsData &&
    window.cppProjectsData.projects) || [];
  var jrvProjects = jrvSource.map(function (jrvP) {
    return {
      rank: jrvP.rank,
      title: jrvP.name,
      level: jrvP.level,
      tier: jrvP.tier,
      done: jrvP.status === "complete",
      demo: jrvP.demo || ""
    };
  });
  var jrvTierColors = [0x3fb950, 0x2ea8a0, 0x58a6ff, 0x7c6cf0, 0xb45fd6, 0xe05d8f, 0xf0b429];
  function jrvHeight(jrvP) { return 0.7 + jrvP.tier * 0.55 + (jrvP.rank % 3) * 0.08; }
  function jrvReducedMotion() {
    return typeof window.matchMedia === "function" && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  }
  function jrvBuildScene(jrvHighlightRank, jrvMini) {
    var jrvScene = new THREE.Scene();
    var jrvGroup = new THREE.Group();
    var jrvMeshes = [];
    jrvProjects.forEach(function (jrvP, jrvI) {
      var jrvH = jrvHeight(jrvP);
      var jrvColor = jrvTierColors[jrvP.tier - 1];
      var jrvIsHighlight = jrvP.rank === jrvHighlightRank;
      var jrvMat;
      if (!jrvP.done) {
        jrvMat = new THREE.MeshBasicMaterial({ color: jrvColor, wireframe: true, transparent: true, opacity: 0.45 });
      } else if (jrvMini && !jrvIsHighlight) {
        jrvMat = new THREE.MeshStandardMaterial({ color: jrvColor, transparent: true, opacity: 0.35, roughness: 0.6 });
      } else {
        jrvMat = new THREE.MeshStandardMaterial({
          color: jrvColor,
          emissive: jrvColor,
          emissiveIntensity: jrvIsHighlight ? 0.85 : 0.35,
          roughness: 0.35,
          metalness: 0.15
        });
      }
      var jrvW = jrvMini ? 0.62 : 0.74;
      var jrvMesh = new THREE.Mesh(new THREE.BoxGeometry(jrvW, jrvH, jrvW), jrvMat);
      jrvMesh.position.set((jrvI - 4.5) * 0.95, jrvH / 2, 0);
      jrvMesh.userData.jrvProject = jrvP;
      jrvGroup.add(jrvMesh);
      jrvMeshes.push(jrvMesh);
      if (!jrvMini) {
        var jrvHit = new THREE.Mesh(
          new THREE.BoxGeometry(0.94, jrvH + 0.7, 0.94),
          new THREE.MeshBasicMaterial({ transparent: true, opacity: 0, depthWrite: false, colorWrite: false })
        );
        jrvHit.position.set((jrvI - 4.5) * 0.95, (jrvH + 0.7) / 2, 0);
        jrvHit.userData.jrvProject = jrvP;
        jrvGroup.add(jrvHit);
        jrvMeshes.push(jrvHit);
      }
      if (jrvP.done) {
        var jrvOrb = new THREE.Mesh(
          new THREE.SphereGeometry(jrvIsHighlight ? 0.24 : 0.16, 20, 20),
          new THREE.MeshStandardMaterial({ color: 0xffffff, emissive: jrvColor, emissiveIntensity: 0.9, roughness: 0.2 })
        );
        jrvOrb.position.set((jrvI - 4.5) * 0.95, jrvH + 0.35, 0);
        jrvOrb.userData.jrvProject = jrvP;
        jrvGroup.add(jrvOrb);
        jrvMeshes.push(jrvOrb);
      }
    });
    var jrvBase = new THREE.Mesh(
      new THREE.BoxGeometry(10.4, 0.12, 1.6),
      new THREE.MeshStandardMaterial({ color: 0x21262d, roughness: 0.8 })
    );
    jrvBase.position.set(0, -0.06, 0);
    jrvGroup.add(jrvBase);
    jrvScene.add(jrvGroup);
    jrvScene.add(new THREE.AmbientLight(0xffffff, 0.75));
    var jrvLight = new THREE.DirectionalLight(0xffffff, 0.9);
    jrvLight.position.set(6, 10, 8);
    jrvScene.add(jrvLight);
    return { scene: jrvScene, group: jrvGroup, meshes: jrvMeshes };
  }
  function jrvRender(jrvCanvas, jrvHighlightRank, jrvMini, jrvInfoEl) {
    if (typeof THREE === "undefined" || !jrvCanvas) { return false; }
    var jrvRenderer;
    try {
      jrvRenderer = new THREE.WebGLRenderer({ canvas: jrvCanvas, antialias: true, alpha: true });
    } catch (jrvErr) {
      return false;
    }
    if (!jrvRenderer || !jrvRenderer.domElement) { return false; }
    var jrvBuilt = jrvBuildScene(jrvHighlightRank, jrvMini);
    var jrvCamera = new THREE.PerspectiveCamera(42, 2, 0.1, 100);
    var jrvTheta = jrvMini ? 0.35 : 0;
    var jrvPhi = 1.08;
    var jrvRadius = jrvMini ? 11.5 : 10.5;
    var jrvDragging = false;
    var jrvMoved = 0;
    var jrvLastX = 0;
    var jrvLastY = 0;
    var jrvAutoRotate = !jrvReducedMotion();
    var jrvSwingPhase = 0;
    var jrvUserTheta = 0;
    var jrvPauseUntil = 0;
    var jrvLastFrameAt = 0;
    function jrvNow() {
      return (window.performance && typeof window.performance.now === "function") ? window.performance.now() : Date.now();
    }
    function jrvPauseMotion(jrvMs) {
      jrvPauseUntil = Math.max(jrvPauseUntil, jrvNow() + jrvMs);
    }
    function jrvResize() {
      var jrvW = jrvCanvas.clientWidth || 600;
      var jrvH = jrvCanvas.clientHeight || 260;
      jrvRenderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 2));
      jrvRenderer.setSize(jrvW, jrvH, false);
      jrvCamera.aspect = jrvW / jrvH;
      jrvCamera.updateProjectionMatrix();
      if (!jrvMini) {
        var jrvFit = 6.4 / (Math.tan(21 * Math.PI / 180) * jrvCamera.aspect);
        jrvRadius = Math.max(9.5, Math.min(17, jrvFit));
      }
    }
    function jrvPlaceCamera() {
      jrvCamera.position.set(
        jrvRadius * Math.sin(jrvPhi) * Math.sin(jrvTheta),
        jrvRadius * Math.cos(jrvPhi) + 2.2,
        jrvRadius * Math.sin(jrvPhi) * Math.cos(jrvTheta)
      );
      jrvCamera.lookAt(0, 1.9, 0);
    }
    function jrvPick(jrvClientX, jrvClientY) {
      jrvPlaceCamera();
      if (typeof jrvCamera.updateMatrixWorld === "function") { jrvCamera.updateMatrixWorld(); }
      if (typeof jrvBuilt.group.updateMatrixWorld === "function") { jrvBuilt.group.updateMatrixWorld(true); }
      var jrvRect = jrvCanvas.getBoundingClientRect();
      var jrvPointer = new THREE.Vector2(
        ((jrvClientX - jrvRect.left) / jrvRect.width) * 2 - 1,
        -((jrvClientY - jrvRect.top) / jrvRect.height) * 2 + 1
      );
      var jrvRay = new THREE.Raycaster();
      jrvRay.setFromCamera(jrvPointer, jrvCamera);
      var jrvHits = jrvRay.intersectObjects(jrvBuilt.meshes);
      return jrvHits.length ? jrvHits[0].object.userData.jrvProject : null;
    }
    function jrvDescribe(jrvP) {
      if (!jrvInfoEl) { return; }
      if (!jrvP) {
        jrvInfoEl.textContent = "Hover or tap a pillar. Taller and brighter means higher ranking. Click a completed project to open it.";
        return;
      }
      jrvInfoEl.textContent = "P" + jrvP.rank + " " + jrvP.title + " · " + jrvP.level + " · " +
        (jrvP.done ? (jrvP.demo ? "Complete, click to open the live demo" : "Complete, click to jump to its card") : "Upcoming in the roadmap");
    }
    if (!jrvMini) {
      jrvCanvas.addEventListener("pointerenter", function () { jrvPauseMotion(3500); });
      jrvCanvas.addEventListener("pointerdown", function (jrvEv) {
        jrvDragging = true; jrvMoved = 0; jrvLastX = jrvEv.clientX; jrvLastY = jrvEv.clientY;
        jrvPauseMotion(3500);
      });
      window.addEventListener("pointerup", function (jrvEv) {
        if (jrvDragging) {
          jrvPauseMotion(3500);
          var jrvRect = jrvCanvas.getBoundingClientRect();
          var jrvInside = jrvEv.clientX >= jrvRect.left && jrvEv.clientX <= jrvRect.right &&
            jrvEv.clientY >= jrvRect.top && jrvEv.clientY <= jrvRect.bottom;
          if (jrvMoved < 8 && jrvInside) {
            var jrvP = jrvPick(jrvEv.clientX, jrvEv.clientY);
            if (jrvP && jrvP.done && jrvP.demo) { window.location.href = jrvP.demo; }
            else if (jrvP && jrvP.done) {
              var jrvCard = document.getElementById("card-p" + jrvP.rank);
              if (jrvCard) { jrvCard.scrollIntoView({ behavior: jrvReducedMotion() ? "auto" : "smooth", block: "center" }); }
            }
          }
        }
        jrvDragging = false;
      });
      jrvCanvas.addEventListener("pointermove", function (jrvEv) {
        jrvPauseMotion(3500);
        if (jrvDragging) {
          var jrvDx = jrvEv.clientX - jrvLastX;
          var jrvDy = jrvEv.clientY - jrvLastY;
          jrvMoved += Math.abs(jrvDx) + Math.abs(jrvDy);
          jrvUserTheta = Math.max(-0.9, Math.min(0.9, jrvUserTheta - jrvDx * 0.008));
          jrvPhi = Math.max(0.55, Math.min(1.45, jrvPhi - jrvDy * 0.005));
          jrvLastX = jrvEv.clientX; jrvLastY = jrvEv.clientY;
        } else {
          jrvDescribe(jrvPick(jrvEv.clientX, jrvEv.clientY));
        }
      });
      jrvCanvas.addEventListener("pointerleave", function () { jrvDescribe(null); });
    }
    jrvResize();
    window.addEventListener("resize", jrvResize);
    var jrvClock = 0;
    function jrvFrame() {
      jrvClock += 1;
      var jrvNowMs = jrvNow();
      var jrvDt = jrvLastFrameAt ? Math.min(100, jrvNowMs - jrvLastFrameAt) : 16;
      jrvLastFrameAt = jrvNowMs;
      if (jrvMini) {
        if (jrvAutoRotate && !jrvDragging) { jrvTheta += 0.0016; }
      } else if (!jrvAutoRotate) {
        jrvTheta = 0;
        jrvUserTheta = 0;
        jrvPhi = 1.08;
      } else if (jrvDragging || jrvNowMs < jrvPauseUntil) {
        jrvTheta = 0.35 * Math.sin(jrvSwingPhase) + jrvUserTheta;
      } else {
        jrvSwingPhase += jrvDt * (2 * Math.PI / 14000);
        jrvUserTheta += (0 - jrvUserTheta) * Math.min(1, jrvDt * 0.0015);
        if (Math.abs(jrvUserTheta) < 0.001) { jrvUserTheta = 0; }
        jrvPhi += (1.08 - jrvPhi) * Math.min(1, jrvDt * 0.0015);
        jrvTheta = 0.35 * Math.sin(jrvSwingPhase) + jrvUserTheta;
      }
      jrvBuilt.group.position.y = jrvReducedMotion() ? 0 : Math.sin(jrvClock * 0.02) * 0.05;
      jrvPlaceCamera();
      jrvRenderer.render(jrvBuilt.scene, jrvCamera);
      window.requestAnimationFrame(jrvFrame);
    }
    jrvFrame();
    return true;
  }
  function jrvInitHero() {
    var jrvCanvas = document.getElementById("jrvHeroCanvas");
    var jrvWrap = document.getElementById("jrvHero");
    if (!jrvCanvas || !jrvWrap) { return; }
    if (!jrvProjects.length) { jrvWrap.style.display = "none"; return; }
    var jrvOk = false;
    try { jrvOk = jrvRender(jrvCanvas, 0, false, document.getElementById("jrvHeroInfo")); } catch (jrvErr) { jrvOk = false; }
    if (!jrvOk) { jrvWrap.style.display = "none"; }
  }
  function jrvInitBadge() {
    var jrvCanvas = document.getElementById("jrvBadgeCanvas");
    if (!jrvCanvas) { return; }
    if (!jrvProjects.length) { jrvCanvas.style.display = "none"; return; }
    var jrvRank = parseInt(jrvCanvas.getAttribute("data-rank"), 10) || 0;
    var jrvOk = false;
    try { jrvOk = jrvRender(jrvCanvas, jrvRank, true, null); } catch (jrvErr) { jrvOk = false; }
    if (!jrvOk) { jrvCanvas.style.display = "none"; }
  }
  window.javaRankViz = { projects: jrvProjects, initHero: jrvInitHero, initBadge: jrvInitBadge };
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", function () { jrvInitHero(); jrvInitBadge(); });
  } else {
    jrvInitHero();
    jrvInitBadge();
  }
})();
