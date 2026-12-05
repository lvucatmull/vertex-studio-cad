import { useEffect } from "react";
export function usePlayback(playing, current, command) {
  useEffect(() => {
    if (!playing) return;
    let id;
    const start = performance.now(),
      initial = current.current.frame;
    const tick = (now) => {
      const doc = current.current;
      command(
        {
          op: "seek",
          frame:
            1 + ((initial - 1 + ((now - start) * doc.fps) / 1000) % doc.end),
        },
        false,
      );
      id = requestAnimationFrame(tick);
    };
    id = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(id);
  }, [playing, command]);
}
