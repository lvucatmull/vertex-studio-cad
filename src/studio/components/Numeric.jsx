import { useState, useEffect } from "react";
export function Numeric({
  label,
  value,
  onCommit,
  disabled = false,
  min,
  max,
  step = 0.1,
}) {
  const [d, setD] = useState(String(value));
  useEffect(() => setD(String(+Number(value).toFixed(3))), [value]);
  return (
    <input
      aria-label={label}
      type="number"
      value={d}
      min={min}
      max={max}
      step={step}
      disabled={disabled}
      onChange={(e) => setD(e.target.value)}
      onBlur={() => {
        if (d !== "" && Number.isFinite(+d) && +d !== value) onCommit(+d);
        setD(String(+Number(value).toFixed(3)));
      }}
      onKeyDown={(e) => {
        if (e.key === "Enter") e.currentTarget.blur();
      }}
    />
  );
}
