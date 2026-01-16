#!/usr/bin/env node
// Tool to test parsing of opening_hours strings from a file
// Reads opening_hours.txt from the build directory, attempts to parse each line,
// and reports failures and statistics.

import opening_hours from '../build/opening_hours.js';
import { createReadStream } from 'node:fs';
import { createInterface } from 'node:readline';

const filename = process.argv[2] || 'cpp/build/opening_hours.txt';

let total = 0;
let passed = 0;
let failed = 0;

const fileStream = createReadStream(filename);
const rl = createInterface({
    input: fileStream,
    crlfDelay: Infinity
});

fileStream.on('error', (err) => {
    console.error(`Error: Could not open file: ${filename}`);
    console.error(err.message);
    process.exit(1);
});

for await (const line of rl) {
    // Skip empty lines and comments
    if (line.length === 0 || line[0] === '#') {
        continue;
    }

    total++;

    try {
        new opening_hours(line, null, { mode: 0 });
        passed++;
    } catch (e) {
        failed++;
        console.log(line);
    }
}

// Print summary to stderr so it doesn't mix with failed lines
console.error('\n========== Summary ==========');
console.error(`Total lines:  ${total}`);
console.error(`Passed:       ${passed} (${total > 0 ? (100.0 * passed / total).toFixed(4) : 0}%)`);
console.error(`Failed:       ${failed} (${total > 0 ? (100.0 * failed / total).toFixed(4) : 0}%)`);

process.exit(failed > 0 ? 1 : 0);
