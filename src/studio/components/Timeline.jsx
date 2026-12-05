import { Numeric } from "./Numeric.jsx";
import { names, short, colors } from "../project.js";
export function Timeline({
  s,
  active,
  channel,
  selectedKey,
  keys,
  selectedKeyData: key,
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
}) {
  return (
    <section className="timeline">
      <div className="timeline-bar">
        <div className="tabs">
          {["Dope sheet", "Graph editor"].map((t) => (
            <button
              key={t}
              className={t === tab ? "active" : ""}
              onClick={() => setTab(t)}
            >
              {t}
            </button>
          ))}
        </div>
        <span className="caption">
          {active?.name.replace("_JNT", "")} /{" "}
          <b style={{ color: colors[channel % 3] }}>{short[channel]}</b>
        </span>
        <span className="spacer" />
        <button
          aria-label="First frame"
          onClick={() => seek(1)}
          disabled={!s || recording}
        >
          |◀
        </button>
        <button
          aria-label={playing ? "Pause" : "Play"}
          className="play"
          onClick={() => setPlaying((v) => !v)}
          disabled={!s || recording}
        >
          {playing ? "Ⅱ" : "▶"}
        </button>
        <button
          aria-label="Last frame"
          onClick={() => seek(s.end)}
          disabled={!s || recording}
        >
          ▶|
        </button>
        <div className="frame">
          <Numeric
            label="Current frame"
            value={Math.round(s?.frame || 1)}
            min={1}
            max={s?.end || 96}
            disabled={!s || recording}
            onCommit={seek}
          />
          <span>/ {s?.end || 96}</span>
        </div>
        <span className="fps">{s?.fps || 24} FPS</span>
      </div>
      <div className="time-content">
        <div className="track-labels">
          <b>{tab === "Dope sheet" ? "CHANNELS" : "VALUE"}</b>
          {tab === "Dope sheet" ? (
            names.map((name, c) => (
              <button
                key={name}
                className={c === channel ? "selected" : ""}
                onClick={() => {
                  setChannel(c);
                  setKey(null);
                }}
              >
                <i style={{ background: colors[c % 3] }} />
                {name}
                <small>{active?.channels[c].keys.length || 0}</small>
              </button>
            ))
          ) : (
            <div className="graph-caption">
              <b style={{ color: colors[channel % 3] }}>{short[channel]}</b>
              <span>{value.toFixed(2)}</span>
              <p>
                Drag a key to change time and value. Edit outgoing interpolation
                below.
              </p>
            </div>
          )}
        </div>
        <div className="track-area">
          {tab === "Dope sheet" ? (
            <>
              <div className="ruler">
                {Array.from({ length: 9 }, (_, i) => (
                  <span key={i} style={{ left: i * 12.5 + "%" }}>
                    {Math.round(1 + (i * ((s?.end || 96) - 1)) / 8)}
                  </span>
                ))}
              </div>
              <input
                aria-label="Timeline scrub"
                className="scrubber"
                type="range"
                min="1"
                max={s?.end || 96}
                value={s?.frame || 1}
                step="1"
                disabled={!s || recording}
                onChange={(e) => seek(+e.target.value)}
              />
              <div className="tracks">
                {names.map((name, c) => (
                  <div
                    className={`track ${c === channel ? "selected" : ""}`}
                    key={name}
                    onDoubleClick={(e) => {
                      const r = e.currentTarget.getBoundingClientRect();
                      seek(
                        Math.round(
                          1 + ((e.clientX - r.left) / r.width) * (s.end - 1),
                        ),
                      );
                      command({ op: "key", joint, channel: c });
                      setChannel(c);
                    }}
                  >
                    {active?.channels[c].keys.map((k) => (
                      <button
                        key={k.frame}
                        className={`diamond ${c === channel && k.frame === selectedKey ? "picked" : ""}`}
                        style={{
                          left: ((k.frame - 1) / (s.end - 1)) * 100 + "%",
                          color: colors[c % 3],
                        }}
                        aria-label={`${name} key frame ${k.frame}`}
                        onClick={() => {
                          setChannel(c);
                          setKey(k.frame);
                          seek(k.frame);
                        }}
                        onPointerDown={(e) => {
                          setChannel(c);
                          begin(e, {
                            type: "key",
                            from: k.frame,
                            width:
                              e.currentTarget.parentElement.getBoundingClientRect()
                                .width,
                          });
                        }}
                        onPointerUp={finish}
                      >
                        ◆
                      </button>
                    ))}
                  </div>
                ))}
              </div>
              <div
                className="playhead"
                style={{
                  left:
                    (((s?.frame || 1) - 1) / ((s?.end || 96) - 1)) * 100 + "%",
                }}
              >
                <span>{Math.round(s?.frame || 1)}</span>
              </div>
            </>
          ) : (
            <svg
              aria-label="Animation curve editor"
              className="curve"
              viewBox="0 0 960 185"
              preserveAspectRatio="none"
            >
              {[0, 1, 2, 3, 4].map((i) => (
                <g key={i}>
                  <line
                    x1="56"
                    x2="936"
                    y1={28 + i * 32.5}
                    y2={28 + i * 32.5}
                  />
                  <text x="5" y={32 + i * 32.5}>
                    {(max - (i * range) / 4).toFixed(0)}
                  </text>
                </g>
              ))}
              <path
                d={path}
                fill="none"
                stroke={colors[channel % 3]}
                strokeWidth="2"
              />
              <line
                className="graph-playhead"
                x1={gx(s?.frame || 1)}
                x2={gx(s?.frame || 1)}
                y1="10"
                y2="178"
              />
              {keys.map((k) => (
                <circle
                  key={k.frame}
                  role="button"
                  tabIndex="0"
                  aria-label={"Curve key frame " + k.frame}
                  cx={gx(k.frame)}
                  cy={gy(k.value)}
                  r={k.frame === selectedKey ? 6 : 4.5}
                  fill={k.frame === selectedKey ? "#fff" : colors[channel % 3]}
                  onClick={() => {
                    setKey(k.frame);
                    seek(k.frame);
                  }}
                  onPointerDown={(e) => {
                    const r =
                      e.currentTarget.ownerSVGElement.getBoundingClientRect();
                    begin(e, {
                      type: "curve",
                      from: k.frame,
                      value: k.value,
                      width: (r.width * 880) / 960,
                      height: (r.height * 130) / 185,
                      range,
                    });
                  }}
                  onPointerUp={finish}
                />
              ))}
            </svg>
          )}
        </div>
      </div>
      <div className="key-editor">
        <span>KEY EDITOR</span>
        {key ? (
          <>
            <b>{short[channel]}</b>
            <label>
              Frame
              <Numeric
                label="Key frame"
                value={key.frame}
                min={1}
                max={s.end}
                disabled={recording}
                onCommit={(to) => {
                  const result = scoped({ op: "move", from: key.frame, to });
                  if (!result?.error) setKey(to);
                }}
              />
            </label>
            <label>
              Value
              <Numeric
                label="Key value"
                value={key.value}
                disabled={recording}
                onCommit={(v) =>
                  scoped({ op: "keyEdit", from: key.frame, value: v })
                }
              />
            </label>
            <label>
              Outgoing
              <select
                aria-label="Key interpolation"
                value={key.mode}
                disabled={recording}
                onChange={(e) =>
                  scoped({
                    op: "keyEdit",
                    from: key.frame,
                    mode: e.target.value,
                  })
                }
              >
                <option value="linear">Linear</option>
                <option value="smooth">Smooth</option>
                <option value="step">Step</option>
              </select>
            </label>
            <button
              className="delete"
              onClick={() => {
                scoped({ op: "delete", from: key.frame });
                setKey(null);
              }}
              disabled={recording}
            >
              Delete key
            </button>
          </>
        ) : (
          <>
            <small>
              Select a diamond to edit · drag to retime · double-click a track
              to add
            </small>
            <span className="spacer" />
            <button
              onClick={() => {
                scoped({ op: "key" });
                setKey(Math.round(s.frame));
              }}
              disabled={!s || recording}
            >
              ◆ Key {short[channel]}
            </button>
          </>
        )}
      </div>
    </section>
  );
}
