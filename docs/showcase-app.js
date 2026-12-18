// #20
"use strict";
(function () {
  function jsaStart() {
    var jsaRoot = document.getElementById("showcaseRoot");
    var jsaFallback = document.getElementById("staticFallback");
    if (!jsaRoot) { return; }
    if (typeof React === "undefined" || typeof ReactDOM === "undefined" ||
        typeof window.cppProjectsData === "undefined") {
      return;
    }
    var jsaData = window.cppProjectsData;
    var jsaProjects = jsaData.projects;
    var jsaH = React.createElement;

    function jsaCard(jsaP) {
      var jsaLinks = [];
      if (jsaP.demo) {
        jsaLinks.push(jsaH("a", { key: "demo", className: "demo", href: jsaP.demo }, "Live demo"));
      }
      if (jsaP.code) {
        jsaLinks.push(jsaH("a", { key: "code", href: jsaData.codeBaseUrl + jsaP.code }, "View C++ code"));
      }
      var jsaTags = jsaP.tags.map(function (jsaTag) {
        return jsaH("span", { key: jsaTag, className: "tag" }, jsaTag);
      });
      return jsaH("section", {
        key: jsaP.rank,
        id: "card-p" + jsaP.rank,
        className: "card" + (jsaP.status === "upcoming" ? " upcoming" : "")
      },
        jsaH("span", { className: "level" },
          "P" + jsaP.rank + " \u00B7 " + jsaP.level +
          (jsaP.status === "upcoming" ? " \u00B7 Upcoming" : "")),
        jsaH("h2", null, jsaP.name),
        jsaH("p", null, jsaP.description),
        jsaH("div", { className: "tags" }, jsaTags),
        jsaLinks.length ? jsaH("div", { className: "links" }, jsaLinks) : null
      );
    }

    function jsaApp() {
      var jsaQueryState = React.useState("");
      var jsaQuery = jsaQueryState[0];
      var jsaSetQuery = jsaQueryState[1];
      var jsaLevelState = React.useState("All levels");
      var jsaLevel = jsaLevelState[0];
      var jsaSetLevel = jsaLevelState[1];
      var jsaStatusState = React.useState("All statuses");
      var jsaStatus = jsaStatusState[0];
      var jsaSetStatus = jsaStatusState[1];
      var jsaDone = jsaProjects.filter(function (jsaP) { return jsaP.status === "complete"; }).length;
      var jsaNeedle = jsaQuery.trim().toLowerCase();
      var jsaVisible = jsaProjects.filter(function (jsaP) {
        if (jsaLevel !== "All levels" && jsaP.level !== jsaLevel) { return false; }
        if (jsaStatus === "Complete" && jsaP.status !== "complete") { return false; }
        if (jsaStatus === "Upcoming" && jsaP.status !== "upcoming") { return false; }
        if (!jsaNeedle) { return true; }
        var jsaHay = ("p" + jsaP.rank + " " + jsaP.name + " " + jsaP.level + " " +
          jsaP.description + " " + jsaP.tags.join(" ")).toLowerCase();
        return jsaHay.indexOf(jsaNeedle) !== -1;
      });
      var jsaLevelOptions = ["All levels"].concat(jsaData.levels).map(function (jsaOpt) {
        return jsaH("option", { key: jsaOpt, value: jsaOpt }, jsaOpt);
      });
      var jsaStatusOptions = ["All statuses", "Complete", "Upcoming"].map(function (jsaOpt) {
        return jsaH("option", { key: jsaOpt, value: jsaOpt }, jsaOpt);
      });
      return jsaH("div", null,
        jsaH("div", { className: "progress" },
          jsaH("strong", null, "Progress: " + jsaDone + " of " + jsaProjects.length + " projects"),
          jsaH("div", {
            className: "bar", role: "progressbar",
            "aria-valuenow": jsaDone, "aria-valuemin": 0, "aria-valuemax": jsaProjects.length
          }, jsaH("div", { style: { width: (jsaDone * 100 / jsaProjects.length) + "%" } })),
          jsaH("p", { className: "sub" },
            "Rendered with React from the shared project data. Search and filter the ten projects by name, concept, level, or status.")
        ),
        jsaH("div", { className: "controls" },
          jsaH("input", {
            type: "search",
            placeholder: "Search projects or concepts, e.g. parser",
            "aria-label": "Search projects",
            value: jsaQuery,
            onChange: function (jsaEv) { jsaSetQuery(jsaEv.target.value); }
          }),
          jsaH("select", {
            "aria-label": "Filter by level",
            value: jsaLevel,
            onChange: function (jsaEv) { jsaSetLevel(jsaEv.target.value); }
          }, jsaLevelOptions),
          jsaH("select", {
            "aria-label": "Filter by status",
            value: jsaStatus,
            onChange: function (jsaEv) { jsaSetStatus(jsaEv.target.value); }
          }, jsaStatusOptions)
        ),
        jsaH("p", { className: "sub", role: "status" },
          "Showing " + jsaVisible.length + " of " + jsaProjects.length + " projects."),
        jsaVisible.length
          ? jsaH("div", { className: "grid" }, jsaVisible.map(jsaCard))
          : jsaH("p", { className: "sub" }, "No projects match. Clear the search or choose another filter.")
      );
    }

    try {
      var jsaReactRoot = ReactDOM.createRoot(jsaRoot);
      jsaReactRoot.render(jsaH(jsaApp));
      if (jsaFallback) { jsaFallback.style.display = "none"; }
    } catch (jsaErr) {
      jsaRoot.innerHTML = "";
      if (jsaFallback) { jsaFallback.style.display = ""; }
    }
  }
  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", jsaStart);
  } else {
    jsaStart();
  }
})();
