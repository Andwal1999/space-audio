// Prints the HTML manual (tools/docs/build_manual.py) to an A4 PDF with Chromium (Playwright).
// Usage: node tools/docs/manual_pdf.cjs instrukcja.html instrukcja.pdf
// Needs: npm i playwright (and a Chromium for it). Not part of CI: the installer ships the HTML manual.
const { chromium } = require('playwright');
const { pathToFileURL } = require('node:url');
const path = require('node:path');

(async () => {
const [, , input, output] = process.argv;
if (!input || !output) { console.error('usage: node manual_pdf.cjs <input.html> <output.pdf>'); process.exit(2); }
const browser = await chromium.launch();
const page = await browser.newPage();
await page.goto(pathToFileURL(path.resolve(input)).href, { waitUntil: 'load' });
await page.pdf({
  path: output, format: 'A4', printBackground: true,
  displayHeaderFooter: true, headerTemplate: '<span></span>',
  footerTemplate: '<div style="font-size:8pt;width:100%;text-align:center;color:#666">SPACE REVERB · instrukcja · <span class="pageNumber"></span> / <span class="totalPages"></span></div>',
  margin: { top: '16mm', bottom: '18mm', left: '14mm', right: '14mm' },
});
await browser.close();
console.log(`manual_pdf: ${output}`);
})();
