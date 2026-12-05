import {spawnSync} from 'node:child_process';
import fs from 'node:fs/promises';
import assert from 'node:assert/strict';
const [file,output]=process.argv.slice(2);assert(file&&output,'video and report path required');
const r=spawnSync(process.env.FFMPEG||'ffmpeg',['-v','error','-i',file,'-vf','scale=320:180','-pix_fmt','gray','-fps_mode','passthrough','-f','rawvideo','pipe:1'],{maxBuffer:32*1024*1024});if(r.error)throw r.error;assert.equal(r.status,0,r.stderr.toString());
const pixels=320*180;assert.equal(r.stdout.length,pixels*288);const changes=[];
for(let frame=1;frame<288;frame++){
 let sum=0,backdrop=0,max=0;
 for(let i=0;i<pixels;i++){const d=Math.abs(r.stdout[frame*pixels+i]-r.stdout[(frame-1)*pixels+i]);sum+=d;max=Math.max(max,d);if(i<320*32)backdrop+=d;}
 changes.push({sourceFrame:frame+1,meanDelta:sum/pixels,backdropMeanDelta:backdrop/(320*32),maxPixelDelta:max});
}
// Detect whole-frame flashes and unstable empty backdrop. Motion is intentional;
// this is a flash heuristic, complemented by bit-exact repeated-input core tests.
const maxMean=Math.max(...changes.map(x=>x.meanDelta)),maxBackdrop=Math.max(...changes.map(x=>x.backdropMeanDelta));
assert(maxMean<8,'no whole-frame luminance flash');assert(maxBackdrop<1,'stable empty backdrop');
const proof={file,frames:288,analysisResolution:[320,180],maxMeanDelta:maxMean,maxBackdropMeanDelta:maxBackdrop,thresholds:{meanDelta:8,backdropMeanDelta:1},scope:'whole-frame flash/backdrop heuristic; deterministic sampling verified separately by core tests; does not prove absence of all local temporal aliasing',changes};
await fs.writeFile(output,JSON.stringify(proof,null,2));console.log(JSON.stringify({maxMean,maxBackdrop,frames:288}));
