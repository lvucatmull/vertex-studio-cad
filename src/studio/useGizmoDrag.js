import { useEffect } from "react";
export function useGizmoDrag({ command, drag, setPlaying, recording, legacy }) {
  useEffect(() => {
    let raf;
    const flush = () => {
      const d = drag.current;
      if (d?.type !== "gizmo" || !d.dirty) return;
      d.dirty = false;
      const length = Math.hypot(...d.direction);
      const direction =
        length > 2 ? d.direction.map((v) => v / length) : [1, 0];
      const distance =
        (d.latest[0] - d.x) * direction[0] + (d.latest[1] - d.y) * direction[1];
      command(
        {
          op: "drag",
          joint: d.joint,
          axis: d.axis,
          tool: d.tool,
          amount: distance * (d.tool === "Rotate" ? 0.5 : 0.01),
          legacy: d.legacy,
        },
        false,
      );
    };
    const tick = () => {
      flush();
      raf = requestAnimationFrame(tick);
    };
    raf = requestAnimationFrame(tick);
    const move = (e) => {
      const d = drag.current;
      if (d?.type === "gizmo") {
        d.latest = [e.clientX, e.clientY];
        d.dirty = true;
      }
    };
    const up = (e) => {
      if (drag.current?.type !== "gizmo") return;
      move(e);
      flush();
      command({ op: "endDrag" });
      drag.current = null;
    };
    const cancel = () => {
      if (drag.current?.type === "gizmo") {
        command({ op: "cancelDrag" }, false);
        drag.current = null;
      }
    };
    window.addEventListener("pointermove", move);
    window.addEventListener("pointerup", up);
    window.addEventListener("pointercancel", cancel);
    window.addEventListener("blur", cancel);
    return () => {
      cancelAnimationFrame(raf);
      window.removeEventListener("pointermove", move);
      window.removeEventListener("pointerup", up);
      window.removeEventListener("pointercancel", cancel);
      window.removeEventListener("blur", cancel);
    };
  }, [command, drag]);
  const beginGizmo = (e, data) => {
    if (recording) return;
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    setPlaying(false);
    command({ op: "beginDrag" }, false);
    drag.current = {
      ...data,
      legacy,
      x: e.clientX,
      y: e.clientY,
      latest: [e.clientX, e.clientY],
      dirty: false,
    };
  };
  return { beginGizmo };
}
