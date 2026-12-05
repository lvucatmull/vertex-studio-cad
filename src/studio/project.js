export const names = [
  "Translate X",
  "Translate Y",
  "Translate Z",
  "Rotate X",
  "Rotate Y",
  "Rotate Z",
  "Scale X",
  "Scale Y",
  "Scale Z",
];
export const short = ["TX", "TY", "TZ", "RX", "RY", "RZ", "SX", "SY", "SZ"],
  colors = ["#e59889", "#a9cc91", "#8bb5de"];
export const storage = "animation-studio-recovery-v1";
export const project = (s) => {
  const {
    ready,
    error,
    undo,
    redo,
    evaluated,
    world,
    screen,
    screenAxes,
    selected,
    rig,
    meshProbe,
    draftCount,
    ...data
  } = s;
  return data;
};
export function download(blob, name) {
  const url = URL.createObjectURL(blob),
    a = document.createElement("a");
  a.href = url;
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 5000);
}
