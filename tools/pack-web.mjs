import {readFileSync, writeFileSync} from 'node:fs';
import {gzipSync} from 'node:zlib';
import {transformSync} from 'esbuild';

const srcPath = new URL('../main/web/index.html', import.meta.url);
const outPath = new URL('../main/web/index.html.gz', import.meta.url);
const raw = readFileSync(srcPath, 'utf8');

const cssMin = (css) => transformSync(css, {
  loader: 'css',
  minifyWhitespace: true,
  minifySyntax: true,
}).code.trim();

const jsMin = (js) => transformSync(js, {
  loader: 'js',
  minifyWhitespace: true,
  minifySyntax: true,
  minifyIdentifiers: false,
  target: 'es2020',
}).code.trim();

const htmlMin = (part) => part
  .replace(/<!--[\s\S]*?-->/g, '')
  .replace(/>\s+</g, '><')
  .replace(/\s+/g, ' ');

const parts = raw.split(/(<style>[\s\S]*?<\/style>|<script>[\s\S]*?<\/script>)/);
const packed = parts.map((part) => {
  if (part.startsWith('<style>')) {
    return `<style>${cssMin(part.slice(7, -8))}</style>`;
  }
  if (part.startsWith('<script>')) {
    return `<script>${jsMin(part.slice(8, -9))}</script>`;
  }
  return htmlMin(part);
}).join('').trim();

const gz = gzipSync(Buffer.from(packed, 'utf8'), {level: 9});
writeFileSync(outPath, gz);
console.log(`Packed web asset: raw=${raw.length} B -> min=${packed.length} B -> gz=${gz.length} B`);
