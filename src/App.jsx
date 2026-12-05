import { useEffect, useRef, useState } from "react";
import { names, short, colors, project, download } from "./studio/project.js";
import { useStudioBridge } from "./studio/useStudioBridge.js";
import { usePlayback } from "./studio/usePlayback.js";
import { Numeric } from "./studio/components/Numeric.jsx";
import { useGizmoDrag } from "./studio/useGizmoDrag.js";
import { RigOverlay } from "./studio/components/RigOverlay.jsx";
import { Timeline } from "./studio/components/Timeline.jsx";
export function App() {
  const iframe = useRef(null),
    file = useRef(null),
    drag = useRef(null);
  const [joint, setJoint] = useState(1),
    [channel, setChannel] = useState(5),
    [selectedKey, setKey] = useState(null),
    [tool, setTool] = useState("Rotate"),
    [tab, setTab] = useState("Dope sheet"),
    [playing, setPlaying] = useState(false),
    [recording, setRecording] = useState(false),
    [query, setQuery] = useState(""),
    [video, setVideo] = useState(null),
    [model, setModel] = useState("industrial-robot-arm-rigged"),
    [poseMode, setPoseMode] = useState("explicit");
  const {
    current,
    screens,
    s,
    status,
    setStatus,
    recovery,
    setRecovery,
    command,
  } = useStudioBridge(iframe, setJoint, setKey);
  usePlayback(playing, current, command);
  useEffect(() => {
    const key = (e) => {
      if (recording) return;
      if (["INPUT", "SELECT", "TEXTAREA"].includes(e.target.tagName)) return;
      if ((e.metaKey || e.ctrlKey) && e.key.toLowerCase() === "z") {
        e.preventDefault();
        command({ op: e.shiftKey ? "redo" : "undo" });
      }
      if (e.code === "Space") {
        e.preventDefault();
        setPlaying((v) => !v);
      }
      if (e.key === "w") setTool("Move");
      if (e.key === "e") setTool("Rotate");
      if (e.key === "r") setTool("Scale");
    };
    window.addEventListener("keydown", key);
    return () => window.removeEventListener("keydown", key);
  }, [command, recording]);
  const select = (i) => {
    setJoint(i);
    setKey(null);
    command({ op: "select", joint: i }, false);
  };
  const seek = (frame) => {
    setPlaying(false);
    command({ op: "seek", frame }, false);
  };
  const scoped = (a) => command({ joint, channel, ...a });
  const safeName = () =>
    current.current.name.replace(/[^a-z0-9_-]/gi, "-") || "shot";
  const save = () => {
    download(
      new Blob([JSON.stringify(project(current.current), null, 2)], {
        type: "application/json",
      }),
      safeName() + ".animation.json",
    );
    setStatus("Project file saved");
  };
  const open = async (e) => {
    const f = e.target.files?.[0];
    e.target.value = "";
    if (!f) return;
    setPlaying(false);
    try {
      if (f.size > 5e6) throw Error("Project is too large");
      const data = JSON.parse(await f.text());
      const result = command({ op: "load", data });
      if (!result.error) {
        setJoint(0);
        setKey(null);
        setRecovery(null);
        setStatus("Opened " + f.name);
      }
    } catch (err) {
      setStatus("Cannot open: " + err.message);
    }
  };
  const newShot = () => {
    setPlaying(false);
    command({ op: "new", model });
    setJoint(0);
    setKey(null);
  };
  const wave = () => {
    setPlaying(false);
    let d = command({ op: "new", model: "portfolio-human-rigged" });
    command({ op: "shot", name: "Human wave", end: 48 });
    command({ op: "poseKey" });
    command({ op: "seek", frame: 24 });
    for (const [name, c, value] of [
      ["RightShoulder_JNT", 5, -125],
      ["RightElbow_JNT", 5, -40],
      ["LeftHip_JNT", 3, 15],
      ["LeftKnee_JNT", 3, -25],
      ["Head_JNT", 5, 8],
    ]) {
      command({
        op: "poseValue",
        joint: d.joints.findIndex((j) => j.name === name),
        channel: c,
        value,
      });
    }
    command({ op: "poseKey" });
    command({ op: "seek", frame: 48 });
    command({
      op: "poseValue",
      joint: d.joints.findIndex((j) => j.name === "RightElbow_JNT"),
      channel: 5,
      value: -85,
    });
    command({ op: "poseKey" });
    seek(24);
    setJoint(d.joints.findIndex((j) => j.name === "RightShoulder_JNT"));
    setModel("portfolio-human-rigged");
  };
  const exportVideo = async () => {
    if (recording) return;
    setPlaying(false);
    const doc = current.current,
      original = doc.frame,
      canvas = iframe.current.contentDocument.getElementById("canvas");
    let stream, recorder;
    setRecording(true);
    setStatus("Recording WebM · keep this tab active");
    try {
      if (!canvas.captureStream || !window.MediaRecorder)
        throw Error("Canvas recording is unavailable");
      command({ op: "seek", frame: 1 }, false);
      await new Promise((r) => setTimeout(r, 150));
      stream = canvas.captureStream(doc.fps);
      const mime = [
        "video/webm;codecs=vp9",
        "video/webm;codecs=vp8",
        "video/webm",
      ].find((x) => MediaRecorder.isTypeSupported(x));
      if (!mime) throw Error("No WebM encoder available");
      recorder = new MediaRecorder(stream, {
        mimeType: mime,
        videoBitsPerSecond: 5000000,
      });
      const chunks = [];
      recorder.ondataavailable = (e) => {
        if (e.data.size) chunks.push(e.data);
      };
      const done = new Promise((resolve, reject) => {
        recorder.onstop = resolve;
        recorder.onerror = (e) =>
          reject(Error(e.error?.message || "Encoder failed"));
      });
      recorder.start(200);
      const start = performance.now();
      await new Promise((resolve) => {
        const tick = (now) => {
          const frame = 1 + ((now - start) * doc.fps) / 1000;
          command({ op: "seek", frame: Math.min(doc.end, frame) }, false);
          if (now - start >= (doc.end / doc.fps) * 1000) resolve();
          else requestAnimationFrame(tick);
        };
        requestAnimationFrame(tick);
      });
      recorder.stop();
      await done;
      const blob = new Blob(chunks, { type: mime });
      if (!blob.size) throw Error("Empty output");
      if (video) URL.revokeObjectURL(video.url);
      setVideo({ url: URL.createObjectURL(blob), size: blob.size });
      download(blob, safeName() + ".webm");
      setStatus(
        `WebM exported · ${Math.round(blob.size / 1024)} KB · ${doc.end / doc.fps}s`,
      );
    } catch (err) {
      if (recorder?.state === "recording") recorder.stop();
      setStatus("Export failed: " + err.message);
    } finally {
      stream?.getTracks().forEach((t) => t.stop());
      setRecording(false);
      command({ op: "seek", frame: original }, false);
    }
  };
  const beginTrack = (e, data) => {
    if (recording) return;
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    drag.current = { ...data, x: e.clientX, y: e.clientY };
  };
  const finishTrack = (e) => {
    const d = drag.current;
    if (!d) return;
    drag.current = null;
    if (d.type === "key" || d.type === "curve") {
      const to = Math.max(
        1,
        Math.min(
          s.end,
          Math.round(d.from + ((e.clientX - d.x) / d.width) * (s.end - 1)),
        ),
      );
      const action = {
        op: d.type === "key" ? "move" : "keyEdit",
        from: d.from,
        to,
      };
      if (d.type === "curve")
        action.value = d.value - ((e.clientY - d.y) / d.height) * d.range;
      if (to !== d.from || d.type === "curve") {
        const result = scoped(action);
        if (!result?.error) setKey(to);
      }
    }
  };
  const { beginGizmo } = useGizmoDrag({
    command,
    drag,
    setPlaying,
    recording,
    legacy: s?.model !== "portfolio-human-rigged" && poseMode === "legacy",
  });
  const begin = (e, data) =>
    data.type === "gizmo"
      ? beginGizmo(e, { ...data, joint, tool })
      : beginTrack(e, data);
  const finish = (e) => {
    if (drag.current?.type !== "gizmo") finishTrack(e);
  };
  const active = s?.joints[joint],
    keys = active?.channels[channel]?.keys || [],
    key = keys.find((k) => k.frame === selectedKey),
    value = s?.evaluated[joint]?.[channel] ?? 0;
  const min = Math.min(-10, ...keys.map((k) => k.value)) - 10,
    max = Math.max(10, ...keys.map((k) => k.value)) + 10,
    range = max - min;
  const gx = (f) => 56 + ((f - 1) / ((s?.end || 96) - 1)) * 880,
    gy = (v) => 158 - ((v - min) / range) * 130;
  let path = "";
  if (keys.length && s) {
    for (let f = 1; f <= s.end; f += Math.max(1, s.end / 300)) {
      let v = keys[0].value;
      if (f >= keys.at(-1).frame) v = keys.at(-1).value;
      else
        for (let i = 1; i < keys.length; i++)
          if (f <= keys[i].frame) {
            const a = keys[i - 1],
              b = keys[i];
            let t = Math.max(0, (f - a.frame) / (b.frame - a.frame));
            if (a.mode === "step") t = 0;
            if (a.mode === "smooth") t = t * t * (3 - 2 * t);
            v = a.value + (b.value - a.value) * t;
            break;
          }
      path += `${path ? "L" : "M"}${gx(f)},${gy(v)} `;
    }
  }
  return (
    <div className={"studio" + (recording ? " is-recording" : "")}>
      <header>
        <a href="#" className="brand">
          <span className="logo">A</span> ANIMATION <span>STUDIO</span>
        </a>
        <i className="divider" />
        <select
          aria-label="New shot character"
          value={model}
          onChange={(e) => setModel(e.target.value)}
          disabled={recording}
        >
          <option value="industrial-robot-arm-rigged">Robot arm</option>
          <option value="portfolio-human-rigged">Portfolio Human</option>
        </select>
        <button onClick={newShot} disabled={!s || recording}>
          New shot
        </button>
        <button onClick={() => file.current.click()} disabled={!s || recording}>
          Open
        </button>
        <button onClick={save} disabled={!s || recording}>
          Save project
        </button>
        <input type="file" accept=".json" hidden ref={file} onChange={open} />
        <button onClick={wave} disabled={!s || recording}>
          Wave example
        </button>
        <div className="spacer" />
        <span className="local">LOCAL WORKSPACE</span>
        <button
          className="export"
          onClick={exportVideo}
          disabled={!s || recording}
        >
          {recording ? "● Recording…" : "↗ Export WebM"}
        </button>
      </header>
      <div className="workspace">
        <div>
          Animate <span>⌄</span>
        </div>
        <b>
          {s?.name || "Loading shot"}{" "}
          <small>
            /{" "}
            {s?.model === "portfolio-human-rigged"
              ? "Portfolio Human"
              : "Industrial arm"}
          </small>
        </b>
        <span className="spacer" />
        <span className="engine">● C++ WASM → WebGPU</span>
        <button
          aria-label="Undo"
          onClick={() => command({ op: "undo" })}
          disabled={!s?.undo || recording}
        >
          ↶
        </button>
        <button
          aria-label="Redo"
          onClick={() => command({ op: "redo" })}
          disabled={!s?.redo || recording}
        >
          ↷
        </button>
      </div>
      {recovery ? (
        <div className="recovery">
          <span>
            Recovered local work: <b>{recovery.name}</b>
          </span>
          <button
            onClick={() => {
              command({ op: "load", data: recovery });
              setJoint(0);
              setRecovery(null);
            }}
          >
            Restore recovery
          </button>
          <button onClick={() => setRecovery(null)}>Keep current shot</button>
        </div>
      ) : null}
      <main>
        <aside className="outliner">
          <div className="panel-title">
            OUTLINER <span>SCENE 01</span>
          </div>
          <input
            aria-label="Search joints"
            className="search"
            placeholder="⌕  Search joints"
            value={query}
            onChange={(e) => setQuery(e.target.value)}
          />
          <div className="root-node">
            ⌄ ◇{" "}
            {s?.model === "portfolio-human-rigged"
              ? "Portfolio_Human"
              : "Industrial_Robot_Arm"}
          </div>
          {s?.joints.map((j, i) => (
            <button
              key={j.name}
              hidden={!j.name.toLowerCase().includes(query.toLowerCase())}
              className={`joint ${i === joint ? "selected" : ""}`}
              style={{ paddingLeft: 16 + Math.min(i, 4) * 12 }}
              onClick={() => select(i)}
            >
              <span>◇</span>
              {j.name.replace("_JNT", "")}
              <small>JNT</small>
            </button>
          ))}
          <div className="outliner-note">
            <span>◎ {s?.joints.length || 0} joints · rigid skin</span>
            <p>
              Choose joints and edit the pose. Edits are a draft until Record
              pose key. Seeking discards the draft.
            </p>
            <a href="/docs.html" target="_blank">
              Workflow & technical notes ↗
            </a>
          </div>
        </aside>
        <section className="center">
          <div className="viewbar">
            <span>Perspective ⌄</span>
            <span>Shaded · Rig points · Grid</span>
            <span>RMB orbit · scroll zoom</span>
          </div>
          <div className="viewport">
            <iframe
              ref={iframe}
              src="/native-runtime/index.html?legacy=1"
              title="C++ WebGPU viewport"
            />
            <div className="tools">
              {["Select", "Move", "Rotate", "Scale"].map((t, i) => (
                <button
                  key={t}
                  aria-label={t + " tool"}
                  title={t + " · " + ["Q", "W", "E", "R"][i]}
                  className={t === tool ? "active" : ""}
                  onClick={() => setTool(t)}
                >
                  {["↖", "↔", "⟳", "⤢"][i]}
                </button>
              ))}
            </div>
            <div className="view-label">
              <small>LIVE SCENE</small>
              <b>{active?.name.replace("_JNT", "") || "Initializing"}</b>
              <span>
                {tool === "Select"
                  ? "Click a rig point to select"
                  : tool + " · drag an axis handle or edit channels"}
              </span>
            </div>
            <RigOverlay
              {...{ s, screens, joint, tool, select, begin, recording }}
            />
            <div className="view-foot">
              <span>01 / PERSPECTIVE</span>
              <span>WASM EVALUATED · {Math.round(s?.frame || 1)}f</span>
            </div>
          </div>
        </section>
        <aside className="inspector">
          <div className="panel-title">
            CHANNEL BOX <span>TRANSFORMS</span>
          </div>
          <div className="selection">
            <span>◇</span>
            <div>
              <b>{active?.name.replace("_JNT", "") || "No selection"}</b>
              <small>Joint · local offset from bind pose</small>
            </div>
          </div>
          <div className="channel-label">
            CHANNEL <span>VALUE / KEY</span>
          </div>
          {names.map((label, c) => (
            <div
              key={label}
              className={`channel ${c === channel ? "chosen" : ""}`}
            >
              <button
                onClick={() => {
                  setChannel(c);
                  setKey(null);
                }}
              >
                <i style={{ background: colors[c % 3] }} />
                {label}
              </button>
              <Numeric
                label={label}
                value={s?.evaluated[joint]?.[c] ?? (c >= 6 ? 1 : 0)}
                disabled={!s || recording}
                min={c >= 6 ? 0.01 : undefined}
                max={c >= 6 ? 100 : undefined}
                onCommit={(v) =>
                  command({
                    op:
                      s.model === "portfolio-human-rigged" ||
                      poseMode === "explicit"
                        ? "poseValue"
                        : "value",
                    joint,
                    channel: c,
                    value: v,
                  })
                }
              />
              <button
                className={`key-btn ${active?.channels[c].keys.some((k) => k.frame === Math.round(s.frame)) ? "keyed" : ""}`}
                aria-label={"Key " + label}
                disabled={!s || recording}
                onClick={() => {
                  setChannel(c);
                  command({ op: "key", joint, channel: c });
                  setKey(Math.round(s.frame));
                }}
              >
                ◆
              </button>
            </div>
          ))}
          <p className="inspector-note">
            Translation in scene units · rotation in degrees.
            <br />
            XYZ Euler offsets · scale ≥ 0.01
          </p>
          <label className="setting">
            Editing
            <select
              aria-label="Pose editing"
              value={
                s?.model === "portfolio-human-rigged" ? "explicit" : poseMode
              }
              disabled={recording || s?.model === "portfolio-human-rigged"}
              onChange={(e) => setPoseMode(e.target.value)}
            >
              <option value="explicit">Explicit pose keys</option>
              <option value="legacy">Legacy channel autokey</option>
            </select>
          </label>
          <button
            className="export"
            onClick={() => {
              setPlaying(false);
              command({ op: "poseKey" });
            }}
            disabled={!s || recording}
          >
            Record pose key
          </button>
          <p>
            {s?.draftCount || 0} draft channels · keys at frame{" "}
            {Math.round(s?.frame || 1)}
          </p>
          <div className="panel-title sub">SHOT SETTINGS</div>
          <label className="setting">
            Name
            <input
              key={s?.name}
              aria-label="Shot name"
              defaultValue={s?.name || ""}
              disabled={!s || recording}
              onBlur={(e) => {
                if (e.target.value !== s.name)
                  command({ op: "shot", name: e.target.value });
              }}
            />
          </label>
          <label className="setting">
            End frame
            <Numeric
              label="Shot end frame"
              value={s?.end || 96}
              min={2}
              max={2400}
              disabled={!s || recording}
              onCommit={(end) => command({ op: "shot", end })}
            />
          </label>
          <label className="setting">
            Frame rate
            <select
              aria-label="Frame rate"
              value={s?.fps || 24}
              disabled={!s || recording}
              onChange={(e) => command({ op: "shot", fps: +e.target.value })}
            >
              {[12, 24, 25, 30, 60].map((f) => (
                <option key={f} value={f}>
                  {f} fps
                </option>
              ))}
            </select>
          </label>
        </aside>
      </main>
      <Timeline
        selectedKeyData={key}
        {...{
          s,
          active,
          channel,
          selectedKey,
          keys,
          value,
          min,
          max,
          range,
          gx,
          gy,
          path,
          tab,
          setTab,
          seek,
          playing,
          setPlaying,
          recording,
          setChannel,
          setKey,
          begin,
          finish,
          command,
          scoped,
        }}
      />
      <footer>
        <i />
        <span role="status">{status}</span>
        <span className="spacer" />
        {video ? (
          <a href={video.url} download="shot.webm">
            Download last WebM
          </a>
        ) : null}
        <span>Autosave local · No cloud</span>
        <span>ANIMATION STUDIO / 01</span>
      </footer>
    </div>
  );
}
