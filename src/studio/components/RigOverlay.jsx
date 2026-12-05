const rgb = ["#ff5252", "#55df7b", "#538cff"];
export function RigOverlay({
  s,
  screens,
  joint,
  tool,
  select,
  begin,
  recording,
}) {
  const points = screens.points || [],
    axes = screens.axes?.[joint],
    origin = points[joint];
  return (
    <div className="rig-layer" data-frame={screens.frame}>
      <svg className="rig-overlay" aria-label="Evaluated skeleton">
        {s?.joints.map((j, i) => (j.parent >= 0 ? null : null))}
        {s?.rig?.map((p, i) =>
          p.parent >= 0 && points[p.parent] && points[i] ? (
            <line
              key={"bone" + i}
              data-bone={i}
              x1={points[p.parent][0]}
              y1={points[p.parent][1]}
              x2={points[i][0]}
              y2={points[i][1]}
              stroke="#f5c76d"
              strokeWidth="2"
              opacity=".85"
            />
          ) : null,
        )}
        {axes && origin
          ? axes.map((tip, a) => (
              <line
                key={"axis" + a}
                data-axis={"XYZ"[a]}
                x1={origin[0]}
                y1={origin[1]}
                x2={tip[0]}
                y2={tip[1]}
                stroke={rgb[a]}
                strokeWidth="3"
              />
            ))
          : null}
        {s?.joints.map((j, i) =>
          points[i] ? (
            <g key={j.name}>
              <circle
                cx={points[i][0]}
                cy={points[i][1]}
                r={i === joint ? 6 : 4}
                fill={i === joint ? "#fff" : "#252b33"}
                stroke={i === joint ? "#fff" : "#f5c76d"}
                strokeWidth="2"
              />
              <circle
                role="button"
                tabIndex="0"
                aria-label={"Rig point " + j.name}
                cx={points[i][0]}
                cy={points[i][1]}
                r="10"
                fill="transparent"
                className="rig-hit"
                onClick={() => !recording && select(i)}
                onKeyDown={(e) => {
                  if (e.key === "Enter") select(i);
                }}
              />
            </g>
          ) : null,
        )}
      </svg>
      {origin && axes
        ? axes.map((tip, axis) => (
            <button
              key={axis}
              aria-label={`${tool} ${"XYZ"[axis]} handle`}
              title={`Local ${"XYZ"[axis]} · drag along the axis`}
              className="local-axis"
              style={{
                left: tip[0],
                top: tip[1],
                color: rgb[axis],
                borderColor: rgb[axis],
              }}
              disabled={recording || tool === "Select"}
              onPointerDown={(e) =>
                begin(e, {
                  type: "gizmo",
                  axis,
                  direction: [tip[0] - origin[0], tip[1] - origin[1]],
                })
              }
            >
              {"XYZ"[axis]}
            </button>
          ))
        : null}
      <span className="rig-legend">
        LIVE RIG · LOCAL <b style={{ color: rgb[0] }}>X</b>{" "}
        <b style={{ color: rgb[1] }}>Y</b> <b style={{ color: rgb[2] }}>Z</b>
      </span>
    </div>
  );
}
