// Exercise the actual WebUI form builder against the native firmware receiver.
import { spawnSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { firmwareForm } from "../src/firmwareForm.ts";

const file = process.argv[2];
const bytes = readFileSync(file);
const md5 = createHash("md5").update(bytes).digest("hex");
const form = await firmwareForm(new File([bytes], "firmware.bin"), "firmware");
const response = new Response(form);
const body = Buffer.from(await response.arrayBuffer());
const header = Buffer.from(response.headers.get("content-type") + "\n");
const result = spawnSync(".pio/host-ota-tests/upload.exe", [file, md5, String(body.length)],
    {input: Buffer.concat([header, body]), timeout: 10000, encoding: "utf8"});
console.log(result.stdout || result.error || result.stderr);
process.exitCode = result.status ?? 1;
