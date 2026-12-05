import { useEffect, useMemo, useState } from "react";
import {
  ArrowClockwise,
  ArrowCounterClockwise,
  ArrowsOut,
  CaretDown,
  CaretRight,
  Check,
  Cube,
  Diamond,
  Eye,
  EyeSlash,
  Gear,
  GridFour,
  Lock,
  LockOpen,
  Magnet,
  MagnifyingGlass,
  MouseSimple,
  Pause,
  Play,
  Plus,
  Selection,
  SkipBack,
  SkipForward,
  Stop,
  TreeStructure,
  X,
} from "@phosphor-icons/react";

const viewports = [
  { id: "perspective", label: "Perspective", image: "/assets/gripper-perspective.png" },
  { id: "top", label: "Top", image: "/assets/gripper-top.png" },
  { id: "front", label: "Front", image: "/assets/gripper-front.png" },
  { id: "side", label: "Side", image: "/assets/gripper-side.png" },
];

const hierarchy = [
  { name: "Gripper_Assembly", depth: 0, kind: "assembly", expanded: true },
  { name: "World", depth: 1, kind: "origin" },
  { name: "Base", depth: 1, kind: "part", expanded: true },
  { name: "Yaw_Joint", depth: 2, kind: "joint" },
  { name: "Pitch_Joint", depth: 2, kind: "joint", expanded: true },
  { name: "Wrist_Controller", depth: 3, kind: "controller" },
  { name: "Roll_Joint", depth: 2, kind: "joint" },
  { name: "Left_Finger", depth: 1, kind: "joint", expanded: true },
  { name: "L_Finger_Joint_01", depth: 2, kind: "joint" },
  { name: "L_Finger_Joint_02", depth: 2, kind: "joint" },
  { name: "L_Finger_Tip", depth: 2, kind: "part" },
  { name: "Right_Finger", depth: 1, kind: "joint", expanded: true },
  { name: "R_Finger_Joint_01", depth: 2, kind: "joint" },
  { name: "R_Finger_Joint_02", depth: 2, kind: "joint" },
  { name: "R_Finger_Tip", depth: 2, kind: "part" },
  { name: "Cables", depth: 1, kind: "group" },
  { name: "Helpers", depth: 1, kind: "group", expanded: true },
  { name: "Global_CTRL", depth: 2, kind: "controller" },
  { name: "Origin", depth: 2, kind: "origin" },
];

const library = ["Actuators", "Base Components", "Fasteners", "Fingers", "Joints", "Materials", "Utilities"];

const tracks = [
  { name: "Wrist_Controller", keys: [1, 40, 48, 144, 240] },
  { name: "Wrist_Joint", keys: [1, 48, 64, 144, 240] },
  { name: "Left_Finger", keys: [12, 48, 64, 80, 96, 112, 128, 144, 160, 240] },
  { name: "Right_Finger", keys: [12, 48, 64, 80, 96, 112, 128, 144, 160, 240] },
  { name: "Global_CTRL", keys: [1, 48, 144, 240] },
];

const rulers = [1, 20, 40, 60, 80, 100, 120, 140, 160, 180, 200, 220, 240];
const workspaces = ["Model", "Rig", "Animate"];

function IconButton({ label, active = false, children, onClick, className = "" }) {
  return (
    <button
      type="button"
      className={`icon-button ${active ? "is-active" : ""} ${className}`}
      aria-label={label}
      title={label}
      onClick={onClick}
    >
      {children}
    </button>
  );
}

function SceneBrowser({ selected, setSelected }) {
  const [query, setQuery] = useState("");
  const [tab, setTab] = useState("Hierarchy");
  const [hidden, setHidden] = useState(new Set());
  const [locked, setLocked] = useState(new Set(["World"]));

  const filtered = useMemo(
    () => hierarchy.filter((item) => item.name.toLowerCase().includes(query.toLowerCase())),
    [query],
  );

  const toggleSet = (setter, current, name) => {
    const next = new Set(current);
    if (next.has(name)) next.delete(name);
    else next.add(name);
    setter(next);
  };

  return (
    <aside className="left-rail" aria-label="Scene browser">
      <div className="panel-tabs" role="tablist" aria-label="Scene browser views">
        {["Hierarchy", "Parts"].map((item) => (
          <button
            type="button"
            role="tab"
            aria-selected={tab === item}
            className={tab === item ? "is-active" : ""}
            onClick={() => setTab(item)}
            key={item}
          >
            {item}
          </button>
        ))}
      </div>

      <div className="search-field">
        <MagnifyingGlass size={14} />
        <input aria-label="Search scene" value={query} placeholder="Search scene…" onChange={(event) => setQuery(event.target.value)} />
      </div>

      {tab === "Hierarchy" ? (
        <div className="tree-list" role="tree" aria-label="Scene hierarchy">
          {filtered.map((item) => (
            <button
              type="button"
              role="treeitem"
              aria-selected={selected === item.name}
              className={`tree-row ${selected === item.name ? "is-selected" : ""}`}
              style={{ "--depth": item.depth }}
              key={item.name}
              onClick={() => setSelected(item.name)}
            >
              <span className="tree-leading">
                {item.expanded ? <CaretDown size={12} /> : item.depth < 2 ? <CaretRight size={12} /> : <span className="tree-spacer" />}
                {item.kind === "controller" ? <Selection size={13} /> : item.kind === "assembly" ? <Cube size={13} /> : <TreeStructure size={13} />}
                <span>{item.name}</span>
              </span>
              <span className="tree-actions">
                <span className="tree-action" role="button" tabIndex={0} aria-label={`${item.name} visibility`} onClick={(event) => { event.stopPropagation(); toggleSet(setHidden, hidden, item.name); }}>
                  {hidden.has(item.name) ? <EyeSlash size={12} /> : <Eye size={12} />}
                </span>
                <span className="tree-action" role="button" tabIndex={0} aria-label={`${item.name} lock`} onClick={(event) => { event.stopPropagation(); toggleSet(setLocked, locked, item.name); }}>
                  {locked.has(item.name) ? <Lock size={11} /> : <LockOpen size={11} />}
                </span>
              </span>
            </button>
          ))}
        </div>
      ) : (
        <div className="parts-panel">
          <div className="part-count">7 reusable part families</div>
          {library.slice(0, 5).map((name) => (
            <button type="button" key={name} onClick={() => setSelected(name)}><Cube size={14} /><span>{name}</span><Plus size={13} /></button>
          ))}
        </div>
      )}

      <section className="library-panel" aria-label="Part library">
        <div className="section-heading"><span>Library</span><span>⌘ 3</span></div>
        <div className="search-field compact"><MagnifyingGlass size={13} /><input aria-label="Search library" placeholder="Search…" /></div>
        {library.map((name) => <button type="button" className="library-row" key={name} onClick={() => setSelected(name)}><CaretRight size={11} /><span>{name}</span></button>)}
      </section>
    </aside>
  );
}

function Viewport({ viewport, active, maximized, onActivate, onMaximize }) {
  return (
    <section className={`viewport viewport-${viewport.id} ${active ? "is-active" : ""} ${maximized ? "is-maximized" : ""}`} onPointerDown={onActivate} aria-label={`${viewport.label} viewport`}>
      <div className="viewport-bar"><span>{viewport.label}</span><IconButton label={`${viewport.label} maximize`} onClick={onMaximize}>{maximized ? <X size={14} /> : <ArrowsOut size={14} />}</IconButton></div>
      <img src={viewport.image} alt={`${viewport.label} view of an articulated industrial robot gripper`} />
      <div className="viewport-origin" aria-hidden="true"><span className="axis axis-y">Y</span><span className="axis axis-x">X</span><span className="axis axis-z">Z</span></div>
      <div className="viewport-gizmo" aria-label="Transform gizmo"><span className="gizmo-label">Wrist</span><span className="gizmo-x">X</span><span className="gizmo-y">Y</span><span className="gizmo-z">Z</span></div>
      <div className="viewport-footer"><span>Grid 10 mm</span><span>{active ? "Active" : "Synced"}</span></div>
    </section>
  );
}

function Inspector({ selected, setStatus }) {
  const [visible, setVisible] = useState(true);
  const [locked, setLocked] = useState(false);
  const [values, setValues] = useState({ tx: "0.000", ty: "0.000", tz: "212.345", rx: "12.500", ry: "-8.250", rz: "45.000" });
  const update = (keyName, value) => { setValues((current) => ({ ...current, [keyName]: value })); setStatus(`Transform ${keyName.toUpperCase()} queued for WASM evaluation`); };
  const axisFields = (prefix, unit) => <div className="axis-fields">{["x", "y", "z"].map((axis) => <label key={`${prefix}${axis}`}><span>{axis.toUpperCase()}</span><input aria-label={`${prefix} ${axis}`} value={values[`${prefix}${axis}`]} onChange={(event) => update(`${prefix}${axis}`, event.target.value)} /><small>{unit}</small></label>)}</div>;

  return (
    <aside className="inspector" aria-label="Properties inspector">
      <div className="inspector-title">
        <div><span className="eyebrow">Selection</span><strong>{selected}</strong></div>
        <div className="toolbar-cluster">
          <IconButton label="Toggle visibility" active={visible} onClick={() => setVisible((value) => !value)}>{visible ? <Eye size={14} /> : <EyeSlash size={14} />}</IconButton>
          <IconButton label="Toggle selection lock" active={locked} onClick={() => setLocked((value) => !value)}>{locked ? <Lock size={13} /> : <LockOpen size={13} />}</IconButton>
        </div>
      </div>
      <div className="inspector-scroll">
        <section className="inspector-section">
          <div className="section-heading"><span>Transform</span><CaretDown size={12} /></div>
          <div className="field-label"><span>Translate</span><span>Local · mm</span></div>{axisFields("t", "")}
          <div className="field-label"><span>Rotate</span><span>Euler · deg</span></div>{axisFields("r", "°")}
          <div className="field-label"><span>Scale</span><span>Linked</span></div>
          <div className="axis-fields">{["X", "Y", "Z"].map((axis) => <label key={axis}><span>{axis}</span><input defaultValue="1.000" /></label>)}</div>
          <label className="select-field"><span>Rotate Order</span><select defaultValue="XYZ"><option>XYZ</option><option>YZX</option><option>ZXY</option></select></label>
        </section>
        <section className="inspector-section">
          <div className="section-heading"><span>Controller</span><CaretDown size={12} /></div>
          <label className="select-field"><span>Shape</span><select defaultValue="Circle"><option>Circle</option><option>Square</option><option>Arrow</option></select></label>
          <label className="value-field"><span>Size</span><input defaultValue="120.000" /><small>mm</small></label>
          {[["Visible", true], ["Selectable", true]].map(([label, checked]) => <div className="toggle-row" key={label}><span>{label}</span><button type="button" className={`checkbox ${checked ? "is-checked" : ""}`} onClick={(event) => event.currentTarget.classList.toggle("is-checked")}><Check size={11} /></button></div>)}
        </section>
        <section className="inspector-section">
          <div className="section-heading"><span>Joint limits</span><CaretDown size={12} /></div>
          <label className="select-field"><span>Mode</span><select defaultValue="Clamp"><option>Clamp</option><option>Soft</option><option>Free</option></select></label>
          {["Yaw (Y)", "Pitch (X)", "Roll (Z)"].map((axis, index) => <div className="limit-row" key={axis}><span>{axis}</span><input defaultValue={index === 2 ? "-90.000" : "-45.000"} aria-label={`${axis} minimum`} /><input defaultValue={index === 2 ? "90.000" : "45.000"} aria-label={`${axis} maximum`} /></div>)}
          <div className="limit-legend"><span>Min (deg)</span><span>Max (deg)</span></div>
        </section>
        <section className="inspector-section compact-section"><div className="section-heading"><span>Constraints</span><CaretDown size={12} /></div><label className="select-field"><span>Parent space</span><select defaultValue="Wrist_Joint_Space"><option>Wrist_Joint_Space</option><option>World</option><option>Global_CTRL</option></select></label></section>
      </div>
    </aside>
  );
}

function Timeline({ frame, setFrame, playing, setPlaying, loop, setLoop, onKey, onToggleGraph }) {
  const playhead = `${((frame - 1) / 239) * 100}%`;
  return (
    <section className="timeline" aria-label="Animation timeline">
      <div className="timeline-toolbar">
        <div className="timeline-title"><strong>Timeline</strong><button type="button"><Plus size={13} /> Track</button></div>
        <div className="transport" aria-label="Playback controls">
          <IconButton label="First frame" onClick={() => setFrame(1)}><SkipBack size={15} weight="fill" /></IconButton>
          <IconButton label={playing ? "Pause" : "Play"} active={playing} onClick={() => setPlaying((value) => !value)}>{playing ? <Pause size={16} weight="fill" /> : <Play size={16} weight="fill" />}</IconButton>
          <IconButton label="Stop" onClick={() => { setPlaying(false); setFrame(1); }}><Stop size={14} weight="fill" /></IconButton>
          <IconButton label="Last frame" onClick={() => setFrame(240)}><SkipForward size={15} weight="fill" /></IconButton>
          <IconButton label="Loop playback" active={loop} onClick={() => setLoop((value) => !value)}><ArrowClockwise size={16} /></IconButton>
          <button type="button" className="key-button" onClick={onKey}><Diamond size={13} weight="fill" /> Key</button>
        </div>
        <div className="range-controls">
          <label>Frame <input value={frame} onChange={(event) => setFrame(Math.max(1, Math.min(240, Number(event.target.value))))} /></label>
          <label>Start <input defaultValue="1" /></label><label>End <input defaultValue="240" /></label>
          <label>FPS <select defaultValue="24"><option>24</option><option>30</option><option>60</option></select></label>
        </div>
      </div>
      <div className="timeline-body">
        <div className="track-labels"><div className="track-ruler-spacer" />{tracks.map((track) => <div className="track-label" key={track.name}><TreeStructure size={12} /><span>{track.name}</span><Eye size={11} /><Lock size={10} /></div>)}</div>
        <div className="track-canvas">
          <div className="ruler">{rulers.map((tick) => <span key={tick} style={{ left: `${((tick - 1) / 239) * 100}%` }}>{tick}</span>)}</div>
          {tracks.map((track) => <div className="track-row" key={track.name}>{rulers.map((tick) => <i className="time-gridline" aria-hidden="true" key={tick} style={{ left: `${((tick - 1) / 239) * 100}%` }} />)}{track.keys.map((keyframe) => <Diamond className={keyframe === frame ? "keyframe is-current" : "keyframe"} size={11} weight="fill" key={keyframe} style={{ left: `${((keyframe - 1) / 239) * 100}%` }} />)}</div>)}
          <div className="playhead" style={{ left: playhead }}><span>{frame}</span></div>
        </div>
        <aside className="clip-panel"><div className="section-heading"><span>Animation Clip</span></div><select aria-label="Animation clip" defaultValue="Base_Animation"><option>Base_Animation</option><option>Grip_Test</option><option>Idle_Loop</option></select><label><span>Start</span><input defaultValue="1" /></label><label><span>End</span><input defaultValue="240" /></label><button type="button" onClick={onToggleGraph}>Open node graph</button></aside>
      </div>
      <input className="frame-scrubber" type="range" min="1" max="240" value={frame} aria-label="Current animation frame" onChange={(event) => setFrame(Number(event.target.value))} />
    </section>
  );
}

function AppHeader({ workspace, setWorkspace, snap, setSnap, setStatus }) {
  const [projectOpen, setProjectOpen] = useState(false);
  return (
    <header className="app-header">
      <div className="workspace-tabs">{workspaces.map((item) => <button type="button" className={workspace === item ? "is-active" : ""} onClick={() => { setWorkspace(item); setStatus(`${item} workspace activated`); }} key={item}>{item}</button>)}</div>
      <div className="tool-strip"><IconButton label="Select tool" active><MouseSimple size={17} weight="fill" /></IconButton><IconButton label="Transform tool"><Selection size={18} /></IconButton><IconButton label="Rotate tool"><ArrowClockwise size={17} /></IconButton><IconButton label="Grid settings"><GridFour size={17} /></IconButton><IconButton label="Snap" active={snap} onClick={() => setSnap((value) => !value)}><Magnet size={17} /></IconButton></div>
      <div className="header-selects">
        <label><span>Workspace</span><select defaultValue="Production"><option>Production</option><option>Modeling</option><option>Animation</option></select></label>
        <div className="project-menu-wrap"><button type="button" className="project-menu" onClick={() => setProjectOpen((value) => !value)}><span>Project</span><strong>Gripper_Assembly</strong><CaretDown size={12} /></button>{projectOpen && <div className="project-popover"><button type="button">Gripper_Assembly</button><button type="button">Quadruped_Prototype</button><button type="button"><Plus size={12} /> New project</button></div>}</div>
      </div>
      <div className="header-actions"><IconButton label="Undo"><ArrowCounterClockwise size={16} /></IconButton><IconButton label="Redo"><ArrowClockwise size={16} /></IconButton><button type="button" className="units-button"><Cube size={14} /><span>mm</span><CaretDown size={11} /></button><button type="button" className={`snap-button ${snap ? "is-active" : ""}`} onClick={() => setSnap((value) => !value)}><Magnet size={14} /> Snap: {snap ? "1.0 mm" : "Off"}</button><a className="docs-link" href="/native-runtime/index.html">WASM</a><a className="docs-link" href="/portfolio-vault/">Docs</a><IconButton label="Settings"><Gear size={17} /></IconButton></div>
    </header>
  );
}

export function App() {
  const [workspace, setWorkspace] = useState("Animate");
  const [selected, setSelected] = useState("Wrist_Controller");
  const [activeView, setActiveView] = useState("perspective");
  const [maximized, setMaximized] = useState(null);
  const [frame, setFrame] = useState(48);
  const [playing, setPlaying] = useState(false);
  const [loop, setLoop] = useState(true);
  const [snap, setSnap] = useState(true);
  const [graphOpen, setGraphOpen] = useState(false);
  const [status, setStatus] = useState("WASM kernel ready");

  useEffect(() => {
    if (!playing) return undefined;
    const timer = window.setInterval(() => setFrame((current) => { if (current >= 240) { if (!loop) { setPlaying(false); return 240; } return 1; } return current + 1; }), 42);
    return () => window.clearInterval(timer);
  }, [playing, loop]);

  return (
    <div className="cad-app">
      <AppHeader workspace={workspace} setWorkspace={setWorkspace} snap={snap} setSnap={setSnap} setStatus={setStatus} />
      <main className="workspace-shell">
        <SceneBrowser selected={selected} setSelected={(name) => { setSelected(name); setStatus(`${name} selected`); }} />
        <section className={`viewport-grid ${maximized ? "has-maximized" : ""}`} aria-label="Synchronized CAD viewports">
          {viewports.map((viewport) => <Viewport key={viewport.id} viewport={viewport} active={activeView === viewport.id} maximized={maximized === viewport.id} onActivate={() => { setActiveView(viewport.id); setStatus(`${viewport.label} viewport active`); }} onMaximize={(event) => { event.stopPropagation(); setMaximized((current) => current === viewport.id ? null : viewport.id); }} />)}
        </section>
        <Inspector selected={selected} setStatus={setStatus} />
      </main>
      <Timeline frame={frame} setFrame={setFrame} playing={playing} setPlaying={setPlaying} loop={loop} setLoop={setLoop} onKey={() => setStatus(`Keyframe committed at frame ${frame}`)} onToggleGraph={() => setGraphOpen((value) => !value)} />
      <footer className="status-bar"><span className="engine-ready"><i /> WASM Ready</span><span>Engine: C++ / WebAssembly</span><span>Memory: 512 MB / 2048 MB</span><span>{status}</span><span>Scene units: millimeters</span><span>Selection: {selected}</span><span>FPS 60.0</span></footer>
      {graphOpen && <aside className="node-drawer" aria-label="Evaluation graph"><div className="node-drawer-header"><strong>Evaluation graph</strong><IconButton label="Close graph" onClick={() => setGraphOpen(false)}><X size={15} /></IconButton></div><div className="node-list"><button type="button"><span>01</span><strong>Dear ImGui input</strong><small>C++ runtime</small></button><button type="button"><span>02</span><strong>Joint constraints</strong><small>C++ solver</small></button><button type="button"><span>03</span><strong>Morph + rig evaluation</strong><small>same WASM arena</small></button><button type="button"><span>04</span><strong>Direct WebGPU upload</strong><small>no JS mesh clone</small></button></div></aside>}
    </div>
  );
}
