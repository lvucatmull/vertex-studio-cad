import test from 'node:test';
import assert from 'node:assert/strict';
import {readFile,readdir,stat} from 'node:fs/promises';
import path from 'node:path';
const root=path.resolve(import.meta.dirname,'..');
test('Korean GitBook pages, navigation and local image links resolve',async()=>{
 const folder=path.join(root,'docs/gitbook'),files=(await readdir(folder)).filter(n=>n.endsWith('.md'));
 assert(files.length>=8);
 for(const file of ['README.md','docs/EXPORT-SPEC.ko.md','docs/EXPORT-REGRESSION.ko.md','docs/MODELING-RENDERING-SPEC.ko.md','deliverables/modeling-rendering/VALIDATION.ko.md',...files.map(n=>'docs/gitbook/'+n)]){
  const text=await readFile(path.join(root,file),'utf8');
  for(const match of text.matchAll(/\[[^\]]*\]\(([^)]+)\)/g)){
   const target=match[1];if(/^(https?:|#)/.test(target))continue;
   assert((await stat(path.resolve(root,path.dirname(file),target.split('#')[0]))).isFile(),file+' → '+target);
  }
 }
 const comparison='deliverables/modeling-rendering/comparison.html',html=await readFile(path.join(root,comparison),'utf8');
 for(const match of html.matchAll(/(?:src|href)="([^"]+)"/g))assert((await stat(path.resolve(root,path.dirname(comparison),match[1]))).isFile(),comparison+' → '+match[1]);
 const config=await readFile(path.join(root,'.gitbook.yaml'),'utf8');assert(config.includes('root: ./docs/gitbook/'));assert(config.includes('SUMMARY.md'));
});
