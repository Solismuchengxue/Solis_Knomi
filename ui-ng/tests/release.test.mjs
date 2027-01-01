import test from "node:test";
import assert from "node:assert/strict";
import { readdirSync, readFileSync } from "node:fs";
import { latestUpdate, repoUrl } from "../src/release.ts";
import * as upload from "../src/firmwareForm.ts";

test("installed WebUI original-image links retain all 15 legacy GIFs", () => {
    const legacy = new URL("../../firmware/DiverOfDark_KNOMI/data/", import.meta.url);
    const names = [
        "AP_Config.gif", "AP_Config_Back.gif", "AfterPrinting.gif", "BTT_LOGO.gif",
        "BeforePrinting.gif", "Disconnect_Back.gif", "Home.gif", "Print_ok.gif",
        "Printing.gif", "Standby.gif", "Voron.gif", "bed_temp.gif", "ext_temp.gif",
        "probing.gif", "qgling.gif",
    ];
    assert.deepEqual(readdirSync(legacy).filter(name => name.endsWith(".gif")).sort(), names);
    const current = readdirSync(new URL("../../data/", import.meta.url));
    for (const name of names) {
        assert.ok(current.includes(name), name);
        const file = new URL(name, legacy);
        assert.equal(readFileSync(file).toString("ascii", 0, 3), "GIF", name);
    }
});

test("loss of the receipt must not implicitly resubmit an upgrade", () => {
    assert.equal(upload.uploadResult(0), "unknown");
    assert.equal(upload.uploadResult(502), "unknown");
    assert.equal(upload.uploadResult(200), "received");
    assert.equal(upload.uploadResult(409), "rejected");
    assert.equal(upload.uploadResult(400), "rejected");
});

test("only this repository's newer release tag, never title or stale upstream cache", async () => {
    const cache = new Map([["availableUpdate", "v99.0.0"]]);
    const storage = {getItem: k => cache.get(k), setItem: (k,v) => cache.set(k,v)};
    const fetcher = async url => {
        assert.equal(url, "https://api.github.com/repos/Solismuchengxue/Solis_Knomi/releases/latest");
        return {ok:true, json:async () => ({tag_name:"v1.2.0", name:"Release notes"})};
    };
    assert.equal(repoUrl, "https://github.com/Solismuchengxue/Solis_Knomi");
    assert.equal(await latestUpdate("1.2.0-rc3",fetcher,storage), "v1.2.0");
    assert.equal(await latestUpdate("1.2.0",fetcher,storage), "");
    assert.equal(await latestUpdate("1.1.0",null,storage), "v1.2.0");
});

test("offline and untrusted release payloads never become update links", async () => {
    const storage = {getItem: () => null, setItem: () => {}};
    for(const fetcher of [async () => {throw Error("offline")}, async () => ({ok:false}),
        async () => ({ok:true,json:async () => ({tag_name:'v3.4.5"><a'})})]) {
        assert.equal(await latestUpdate("1.2.0-rc3",fetcher,storage), "");
    }
});
