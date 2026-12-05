import { useCallback, useEffect, useRef, useState } from "react";
import { storage, project } from "./project.js";
export function useStudioBridge(iframe, setJoint, setKey) {
  const current = useRef(null);
  const [screens, setScreens] = useState({ points: [], axes: [] }),
    [s, setS] = useState(null),
    [status, setStatus] = useState("Starting C++ / WebGPU…"),
    [recovery, setRecovery] = useState(null);
  const command = useCallback((action, save = true) => {
    const win = iframe.current?.contentWindow;
    if (!win?.studioReady) return;
    const next = JSON.parse(
      win.Module.ccall(
        "studio_command",
        "string",
        ["string"],
        [JSON.stringify(action)],
      ),
    );
    current.current = next;
    setS(next);
    if (next.error) setStatus(next.error);
    else if (save && !["seek", "select"].includes(action.op)) {
      try {
        localStorage.setItem(storage, JSON.stringify(project(next)));
        setStatus("Changes recovered locally");
      } catch {
        setStatus("Local recovery unavailable — save a project file");
      }
    }
    return next;
  }, []);
  useEffect(() => {
    const receive = (e) => {
      if (
        e.origin !== location.origin ||
        e.source !== iframe.current?.contentWindow
      )
        return;
      if (e.data.type === "studio-ready") {
        const data = JSON.parse(
          e.source.Module.ccall("studio_state", "string", [], []),
        );
        current.current = data;
        setS(data);
        setStatus("Ready · C++ scene evaluation / direct WebGPU");
        try {
          const old = localStorage.getItem(storage);
          if (old) setRecovery(JSON.parse(old));
        } catch {
          setStatus("Recovery file could not be read");
        }
      }
      if (e.data.type === "studio-camera") {
        const data = JSON.parse(
          e.source.Module.ccall("studio_state", "string", [], []),
        );
        current.current = data;
        setS(data);
        try {
          localStorage.setItem(storage, JSON.stringify(project(data)));
        } catch {
          setStatus("Camera recovery could not be saved");
        }
      }
      if (e.data.type === "studio-error") setStatus(e.data.message);
      if (e.data.type === "studio-screen") setScreens(e.data);
      if (e.data.type === "studio-select") {
        setJoint(e.data.joint);
        setKey(null);
      }
    };
    window.addEventListener("message", receive);
    return () => window.removeEventListener("message", receive);
  }, []);
  return {
    current,
    screens,
    s,
    status,
    setStatus,
    recovery,
    setRecovery,
    command,
  };
}
