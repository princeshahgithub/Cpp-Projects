// #22
"use strict";
const fs = require("fs");
const path = require("path");

const vsRoot = path.resolve(__dirname, "..");
const vsDocs = path.join(vsRoot, "docs");
const vsFailures = [];
const vsNotes = [];

function vsCheck(vsCondition, vsMessage) {
  if (vsCondition) {
    vsNotes.push("PASS " + vsMessage);
  } else {
    vsFailures.push("FAIL " + vsMessage);
  }
}

function vsRead(vsFile) {
  return fs.readFileSync(vsFile, "utf8");
}

function vsStripStrings(vsText) {
  return vsText
    .replace(/"(?:\\.|[^"\\])*"/g, "\"\"")
    .replace(/'(?:\\.|[^'\\])*'/g, "''")
    .replace(/`(?:\\.|[^`\\])*`/g, "``");
}

const vsBannedGlobals = [
  "history", "status", "name", "location", "event", "top", "parent",
  "length", "closed", "origin", "self", "moveTo", "open", "close",
  "focus", "blur", "print", "stop", "find", "alert", "confirm"
];
const vsEmojiPattern = /[\u{1F000}-\u{1FAFF}\u{2600}-\u{27BF}\u{FE0F}]/u;

function vsScanScript(vsLabel, vsCode) {
  const vsStripped = vsStripStrings(vsCode.replace(/^\/\/ #\d+\n/, ""));
  const vsSlashSlash = "/" + "/";
  const vsSlashStar = "/" + "*";
  let vsCommentAt = vsStripped.indexOf(vsSlashSlash);
  let vsHasLineComment = false;
  while (vsCommentAt !== -1) {
    if (vsCommentAt === 0 || vsStripped[vsCommentAt - 1] !== ":") {
      vsHasLineComment = true;
      break;
    }
    vsCommentAt = vsStripped.indexOf(vsSlashSlash, vsCommentAt + 2);
  }
  vsCheck(!vsHasLineComment && !vsStripped.includes(vsSlashStar),
    vsLabel + " has no JavaScript comments");
  vsCheck(!vsEmojiPattern.test(vsCode), vsLabel + " has no emojis");
  const vsDeclPattern = /(?:^|\n)\s*(?:var|let|const|function)\s+([A-Za-z_$][A-Za-z0-9_$]*)/g;
  let vsMatch = vsDeclPattern.exec(vsStripped);
  let vsCollision = "";
  while (vsMatch) {
    if (vsBannedGlobals.includes(vsMatch[1])) {
      vsCollision = vsMatch[1];
      break;
    }
    vsMatch = vsDeclPattern.exec(vsStripped);
  }
  vsCheck(!vsCollision,
    vsLabel + " has no window-global name collisions" + (vsCollision ? " (found " + vsCollision + ")" : ""));
}

function vsScanHtml(vsFile) {
  const vsLabel = "docs/" + path.basename(vsFile);
  const vsText = vsRead(vsFile);
  vsCheck(!vsText.replace(/<!-- #\d+ -->\n?/, "").includes("<!--"), vsLabel + " has no HTML comments");
  vsCheck(!vsEmojiPattern.test(vsText), vsLabel + " has no emojis");
  const vsInlinePattern = /<script>([\s\S]*?)<\/script>/g;
  let vsMatch = vsInlinePattern.exec(vsText);
  let vsIndex = 0;
  while (vsMatch) {
    vsIndex += 1;
    vsScanScript(vsLabel + " inline script " + vsIndex, vsMatch[1]);
    vsMatch = vsInlinePattern.exec(vsText);
  }
  const vsRefPattern = /(href|src)="([^"]+)"/g;
  vsMatch = vsRefPattern.exec(vsText);
  while (vsMatch) {
    const vsAttr = vsMatch[1];
    const vsRef = vsMatch[2];
    if (!/^(https?:|mailto:|#)/.test(vsRef)) {
      const vsTarget = path.join(vsDocs, vsRef.split(/[?#]/)[0]);
      vsCheck(fs.existsSync(vsTarget), vsLabel + " local reference resolves: " + vsRef);
      if (vsAttr === "src" && vsRef.split(/[?#]/)[0].endsWith(".js")) {
        vsCheck(/\?v=\d+$/.test(vsRef),
          vsLabel + " local script is cache-busted with a version query: " + vsRef);
      }
    }
    vsMatch = vsRefPattern.exec(vsText);
  }
}

const vsData = require(path.join(vsDocs, "projects-data.js"));
const vsProjects = vsData.projects;
vsCheck(Array.isArray(vsProjects) && vsProjects.length === 10,
  "shared data lists exactly 10 projects");
const vsRanks = vsProjects.map(function (vsP) { return vsP.rank; });
vsCheck(new Set(vsRanks).size === 10 &&
  vsRanks.every(function (vsRank, vsI) { return vsRank === vsI + 1; }),
  "ranks are unique and ordered 1 to 10");
let vsTierOk = true;
let vsLastTier = 0;
vsProjects.forEach(function (vsP) {
  if (vsP.tier < vsLastTier) { vsTierOk = false; }
  vsLastTier = vsP.tier;
});
vsCheck(vsTierOk, "tiers never decrease as rank increases");
vsProjects.forEach(function (vsP) {
  const vsLabel = "P" + vsP.rank + " " + vsP.name;
  vsCheck(vsData.levels.includes(vsP.level), vsLabel + " level is known: " + vsP.level);
  vsCheck(vsP.status === "complete" || vsP.status === "upcoming",
    vsLabel + " status is complete or upcoming");
  vsCheck(typeof vsP.description === "string" && vsP.description.length > 20,
    vsLabel + " has a description");
  vsCheck(Array.isArray(vsP.tags) && vsP.tags.length > 0, vsLabel + " has tech tags");
  if (vsP.status === "complete") {
    vsCheck(Boolean(vsP.code) && fs.existsSync(path.join(vsRoot, vsP.code)),
      vsLabel + " code file exists: " + vsP.code);
  } else {
    vsCheck(!vsP.demo, vsLabel + " upcoming project has no demo link yet");
  }
  if (vsP.demo) {
    vsCheck(fs.existsSync(path.join(vsDocs, vsP.demo)),
      vsLabel + " demo file exists: docs/" + vsP.demo);
  }
});
const vsDoneCount = vsProjects.filter(function (vsP) { return vsP.status === "complete"; }).length;
vsNotes.push("INFO complete projects: " + vsDoneCount + " of " + vsProjects.length);

const vsIndex = vsRead(path.join(vsDocs, "index.html"));
vsCheck(vsIndex.includes("projects-data.js"), "index loads shared project data");
vsCheck(vsIndex.includes("react.production.min.js"), "index loads pinned React production build");
vsCheck(vsIndex.includes("react-dom.production.min.js"), "index loads pinned ReactDOM production build");
vsCheck(vsIndex.includes("showcase-app.js"), "index loads the React showcase app");
vsCheck(vsIndex.includes("three.min.js"), "index loads pinned Three.js");
vsCheck(vsIndex.includes("staticFallback") && vsIndex.includes("card-p1") &&
  vsIndex.includes("Progress: " + vsDoneCount + " of 10"),
  "index keeps a static fallback list with matching progress");
vsCheck(!vsIndex.toLowerCase().includes("babel"), "index uses no in-browser Babel");

["expense-tracker.html", "quiz-game.html", "scientific-calculator.html", "grade-predictor.html", "ray-tracer.html", "tensor-autograd.html", "raft-consensus.html"]
  .forEach(function (vsName) {
    const vsText = vsRead(path.join(vsDocs, vsName));
    const vsDataAt = vsText.indexOf("projects-data.js");
    const vsBadgeAt = vsText.indexOf("rank-badge.js");
    vsCheck(vsDataAt !== -1 && vsBadgeAt !== -1 && vsDataAt < vsBadgeAt,
      "docs/" + vsName + " loads shared data before the rank badge");
    vsCheck(vsText.includes("Back to all projects") && vsText.includes("jrvBadgeCanvas"),
      "docs/" + vsName + " has back link and rank badge");
  });

fs.readdirSync(vsDocs).sort().forEach(function (vsName) {
  if (vsName.endsWith(".html")) {
    vsScanHtml(path.join(vsDocs, vsName));
  } else if (vsName.endsWith(".js")) {
    vsScanScript("docs/" + vsName, vsRead(path.join(vsDocs, vsName)));
  }
});
vsScanScript("tools/validate-site.js", vsRead(__filename));

vsNotes.forEach(function (vsLine) { console.log(vsLine); });
if (vsFailures.length) {
  vsFailures.forEach(function (vsLine) { console.error(vsLine); });
  console.error("validate-site: " + vsFailures.length + " failure(s), " +
    vsNotes.length + " check(s) passed");
  process.exit(1);
}
console.log("validate-site: all " + vsNotes.length + " checks passed");
