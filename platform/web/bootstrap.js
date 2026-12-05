if (new URLSearchParams(location.search).has("legacy")) import("../../src/legacy.jsx");
else {
  document.documentElement.style.cssText =
    "margin:0;width:100%;height:100%;background:#181e26";
  document.body.style.cssText = "margin:0;width:100%;height:100%";
  document.getElementById("root").innerHTML =
    '<iframe title="Animation Studio C++ Dear ImGui" src="/native-runtime/index.html" style="display:block;position:fixed;inset:0;width:100%;height:100%;border:0"></iframe>';
}
