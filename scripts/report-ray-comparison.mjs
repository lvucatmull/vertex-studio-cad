import fs from 'node:fs/promises';
import path from 'node:path';
import crypto from 'node:crypto';
import assert from 'node:assert/strict';
const root=path.resolve('deliverables/gpu-ray-comparison'),records=[];
const hash=data=>crypto.createHash('sha256').update(data).digest('hex');
for(const platform of ['web','native'])for(const backend of ['cpu','gpu']){
 const dir=path.join(root,`${platform}-${backend}-288`),proof=JSON.parse(await fs.readFile(path.join(dir,'proof.json'),'utf8'));
 const trace=platform==='web'?proof.result.trace:JSON.parse(await fs.readFile(path.join(dir,'native-export-trace.json'),'utf8'));
 assert.equal(trace.length,288);assert.equal(proof.result.completed,true);assert.equal(proof.result.frames,288);assert.equal(proof.result.width,1920);assert.equal(proof.result.height,1080);assert.equal(proof.result.fps,24);
 const wallSeconds=platform==='web'?proof.result.wallMs/1000:proof.result.wallSeconds;
 const initializationMs=platform==='web'?(proof.result.raySystem?.initializationMs||0):proof.result.initializationMs;
 const movie=path.join(dir,`lamp-camera-turn.${platform==='web'?'webm':'mov'}`);
 assert.equal(hash(await fs.readFile(path.join(dir,'input.animation.json'))),proof.sourceSHA256);
 records.push({platform,backend,sourceSHA256:proof.sourceSHA256,wallSeconds,initializationMs,traceRaySeconds:trace.reduce((s,t)=>s+t.rayMs/1000,0),firstRayMs:trace[0].rayMs,meanRemainingRayMs:trace.slice(1).reduce((s,t)=>s+t.rayMs,0)/287,frameRenderSeconds:platform==='web'?trace.reduce((s,t)=>s+t.renderMs/1000,0):null,encodeFlushSeconds:platform==='web'?trace.reduce((s,t)=>s+t.encodeMs/1000,0):null,startedAt:proof.startedAt,finishedAt:proof.finishedAt,movie:movie.substring(root.length+1),movieSHA256:hash(await fs.readFile(movie)),browserVersion:proof.browserVersion,adapter:proof.result.raySystem?.adapter,metalDevice:proof.result.metalDevice});
}
assert(records.every(r=>r.sourceSHA256===records[0].sourceSHA256));
assert.equal(records[0].browserVersion,records[1].browserVersion,"CPU and GPU must use the same installed Chrome build");
for(const r of records)assert(Date.parse(r.finishedAt)>Date.parse(r.startedAt));
for(const platform of ["web","native"]){const pair=records.filter(r=>r.platform===platform).sort((a,b)=>Date.parse(a.startedAt)-Date.parse(b.startedAt));assert(Date.parse(pair[0].finishedAt)<=Date.parse(pair[1].startedAt),"Benchmark processes must run sequentially");}
const comparisons={};for(const platform of ['web','native'])comparisons[platform]=JSON.parse(await fs.readFile(path.join(root,`${platform}-comparison.json`),'utf8'));
const summary={records,raySpeedups:Object.fromEntries(["web","native"].map(p=>[p,records.find(r=>r.platform===p&&r.backend==="cpu").traceRaySeconds/records.find(r=>r.platform===p&&r.backend==="gpu").traceRaySeconds])),speedups:Object.fromEntries(['web','native'].map(p=>[p,records.find(r=>r.platform===p&&r.backend==='cpu').wallSeconds/records.find(r=>r.platform===p&&r.backend==='gpu').wallSeconds])),quality:Object.fromEntries(Object.entries(comparisons).map(([p,c])=>[p,{decodedFramesPerBackend:288,meanMAE:c.meanMAE,maxChannelError:c.maxChannelError,maxLargeFraction:c.maxLargeFraction,stills:c.uncompressedStills.map(({largeGrid120px,...s})=>s)}]))};
await fs.writeFile(path.join(root,'summary.json'),JSON.stringify(summary,null,2));
const fmt=n=>n.toFixed(3),rows=records.map(r=>`| ${r.platform} | ${r.backend.toUpperCase()} | ${fmt(r.wallSeconds)} s | ${fmt(r.initializationMs)} ms | ${fmt(r.traceRaySeconds)} s | ${fmt(r.firstRayMs)} / ${fmt(r.meanRemainingRayMs)} ms |`).join('\n');
const text=`# Lamp CPU / GPU export comparison

Actual completed 1920×1080, 24 fps, source frames 1–288 (12 seconds), four pixel and four shadow samples, one ground reflection. No estimate replaces a run. Source SHA-256: \`${records[0].sourceSHA256}\`.

| Platform | Backend | Full export wall time | Pipeline initialization (included) | Tracing / transfer total | First / remaining mean tracing |
| --- | --- | ---: | ---: | ---: | ---: |
${rows}

Web CPU/GPU tracing-scope ratio: **${fmt(summary.raySpeedups.web)}×**; native: **${fmt(summary.raySpeedups.native)}×**. Scope differences are described below.

Web CPU/GPU total speed ratio: **${fmt(summary.speedups.web)}×**. Native CPU/GPU total speed ratio: **${fmt(summary.speedups.native)}×**. These are single-run ratios within each platform, including encoding and final mux/writer completion; they are not cross-platform or statistical performance claims.

## Machine and execution

Apple M1 Pro (8 CPU cores, 14 GPU cores), 16 GB, macOS 26.6.2 (25G83). Installed Google Chrome ${records[0].browserVersion}, headless, ANGLE Metal, separate persistent CPU/GPU profiles. The WebGPU adapter reports vendor apple, architecture metal-3, fallback=false; Chrome SystemInfo identifies Apple M1 Pro. Native identifies Apple M1 Pro. Both GPU implementations dispatch compute traversal of the same Core-built BVH. Dedicated hardware RT cores are not used. MTLDevice supportsRaytracing=true describes API support, not dedicated RT hardware.

Execution order: native GPU → native CPU → web GPU → web CPU. Native results were integrity-verified and reused after an interrupted session; web full runs were repeated with the frozen build afterward. This is not a claim of four uninterrupted consecutive launches. Each benchmark process closes before the next benchmark launch. Existing user applications, including the previously open Animation Studio shot, stayed open; this is a real desktop workload, not a controlled idle-machine laboratory run. The source file and running shot were preserved. Each input copy was verified byte-for-byte against the source hash above.

All timings use synchronized wall clocks. Web waits for queue completion and read mapping; Metal waits for command-buffer completion and copies shared memory. Web timestamp-query is supported on this adapter but was not instrumented: none of these times are GPU timestamp-query results. Initialization is separately recorded and included in the total. Earlier two-frame smoke runs warmed driver/OS caches; full runs launch fresh application/browser processes and create fresh pipelines. No cold-cache claim is made.

Tracing totals differ in scope: both CPU tracers include Core BVH construction, while GPU adapter timing begins after Core packet preparation; web full-frame render timing and every full export total include that preparation. Per-frame web render/encoder flush values are retained in proof.json. Native residual time includes shared editor drawing, upload, encoding, backpressure and final writer drain and is not labeled pure encoder time. The four pre-encode PNG captures are included in total wall time.

Web uses VP9 6 Mbps, prefer-software, WebCodecs, the existing microsecond-scale WebM muxer. Native uses the existing H.264 24 Mbps AVFoundation MOV encoder. CPU and GPU settings within a platform are identical. Native CPU uses up to eight threads; WASM CPU remains single threaded.

## Frame and quality validation

Both files on each platform decode to 288 frames. All source PTS match i/24 within 1.1 microseconds; CPU/GPU PTS sequences match. All 288 evaluated camera/framing and mesh probes match between backends, and all frame submissions completed before encoding. Full frame-by-frame RGB metrics and 120-pixel error-region grids are in the comparison JSON files; errors are on a 0–255 channel scale, with a large-error pixel defined as any channel difference >10.

| Platform | Decoded mean RGB MAE | Largest channel difference | Maximum frame fraction with error >10 |
| --- | ---: | ---: | ---: |
${['web','native'].map(p=>`| ${p} | ${comparisons[p].meanMAE.toFixed(6)} | ${comparisons[p].maxChannelError} | ${(comparisons[p].maxLargeFraction*100).toFixed(5)}% |`).join('\n')}

Pre-encode first/apex/landing/final gaze still metrics:

| Platform | Source frame | RGB MAE | Maximum channel error | Pixels >10 |
| --- | ---: | ---: | ---: | ---: |
${['web','native'].flatMap(p=>comparisons[p].uncompressedStills.map(s=>`| ${p} | ${s.frame} | ${s.mae.toFixed(6)} | ${s.max} | ${s.largePixels} |`)).join('\n')}

Triangle silhouettes, contact-shadow boundaries and reflected silhouettes are sensitive to CPU/GPU floating point intersection and normalization rounding. Lossy video encoding can spread these small source differences across blocks and subsequent frames. The uncompressed captures isolate renderer error from that codec effect; source images are not claimed bit-identical. See the paired and difference PNGs for first frame, apex (142), landing (166) and final gaze (288). Visual inspection of all eight paired stills found matching framing, lamp pose, lettering, reflection placement and contact shadows, without missing objects or broad shading changes. Directly amplified RGB difference images show sparse silhouette and shadow-boundary pixels. See verification.json for the completed regression checks.

## Outputs and evidence

${records.map(r=>`- [${r.platform} ${r.backend.toUpperCase()} video](${r.movie}) — SHA-256 \`${r.movieSHA256}\``).join('\n')}
- [Web complete RGB/PTS comparison](web-comparison.json), [native complete RGB/PTS comparison](native-comparison.json), [raw timing summary](summary.json), [machine details](system.txt).
- Each run directory contains the exact input, proof, settings/UI capture, source stills, and complete timing trace. Web additionally contains Chrome SystemInfo and a separate profile. Each video has a complete .decode.log.

Reproduce with the commands and limitations in [the implementation guide](../../docs/gpu-raytracing.md), then \`STUDIO_TEST_URL=http://127.0.0.1:5186 FFMPEG=/private/tmp/lamp-ffmpeg sh scripts/run-ray-comparison.sh\` and \`node scripts/report-ray-comparison.mjs\`. A local Vite server and the built WASM/native applications must already be running/available. No measurement scripts switch to a different renderer on failure.
`;
await fs.writeFile(path.join(root,'report.md'),text);console.log(JSON.stringify(summary,null,2));
