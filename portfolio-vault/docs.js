import mermaid from "mermaid";

mermaid.initialize({
  startOnLoad: true,
  securityLevel: "strict",
  theme: "base",
  themeVariables: {
    fontFamily: "Inter, Pretendard, ui-sans-serif, sans-serif",
    fontSize: "13px",
    primaryColor: "#e7f1fa",
    primaryTextColor: "#17212b",
    primaryBorderColor: "#4f83ad",
    secondaryColor: "#eef2f4",
    secondaryTextColor: "#17212b",
    secondaryBorderColor: "#9eabb5",
    tertiaryColor: "#fff6df",
    tertiaryTextColor: "#493c24",
    tertiaryBorderColor: "#b88b3f",
    lineColor: "#596b79",
    noteBkgColor: "#f6f8f9",
    noteTextColor: "#17212b",
    noteBorderColor: "#9eabb5",
    clusterBkg: "#f8fafb",
    clusterBorder: "#aeb8c0",
  },
  flowchart: { curve: "basis", htmlLabels: true, useMaxWidth: true },
  sequence: { useMaxWidth: true, wrap: true },
});

const toggle = document.querySelector(".nav-toggle");
const navigation = document.querySelector(".vault-nav");
const navLinks = Array.from(document.querySelectorAll(".vault-nav a"));

toggle?.addEventListener("click", () => {
  const open = navigation.classList.toggle("is-open");
  toggle.setAttribute("aria-expanded", String(open));
});

navLinks.forEach((link) => link.addEventListener("click", () => {
  navigation.classList.remove("is-open");
  toggle?.setAttribute("aria-expanded", "false");
}));

const sections = Array.from(document.querySelectorAll("main section[id]"));
const observer = new IntersectionObserver((entries) => {
  const visible = entries.filter((entry) => entry.isIntersecting).sort((a, b) => b.intersectionRatio - a.intersectionRatio)[0];
  if (!visible) return;
  navLinks.forEach((link) => link.classList.toggle("is-active", link.getAttribute("href") === `#${visible.target.id}`));
}, { rootMargin: "-20% 0px -68%", threshold: [0, 0.2, 0.5] });

sections.forEach((section) => observer.observe(section));
