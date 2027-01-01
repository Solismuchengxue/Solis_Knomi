<script lang="ts">
    import { locale } from "../locale";
    import source from "../knomi.cfg?raw";
    export let notice: (text:string) => void;
    const code = source.replaceAll("\r\n","\n").trimEnd();
    let panel: HTMLPreElement;
    $: zh = $locale === "zh";
    async function copy() {
        let ok = false;
        try {
            await navigator.clipboard.writeText(code);
            ok = true;
        } catch {
            // Plain HTTP on the printer LAN generally lacks the async Clipboard API.
            const selection = window.getSelection();
            selection?.selectAllChildren(panel);
            try { ok = document.execCommand("copy"); } catch { /* keep selected */ }
            if (ok) selection?.removeAllRanges();
        }
        notice(ok ? (zh ? "已复制" : "Copied") : (zh ? "请手动复制" : "Copy the selection manually"));
    }
</script>

<div data-panel="macro">
    <h3>{zh ? "Klipper 宏配置" : "Klipper macros"}</h3>
    <p>{zh ? "将整段粘贴到 printer.cfg 末尾（如有 SAVE_CONFIG，放在它上方），空闲时保存并重启 Klipper。" :
        "Paste the block at the end of printer.cfg, above SAVE_CONFIG if present. Save and restart Klipper when idle."}</p>
    <div class="kbox">
        <div class="kbar"><b>printer.cfg</b><button id="kcopy" on:click={copy}>{zh ? "复制全部" : "Copy all"}</button></div>
        <pre id="kcfg" bind:this={panel}>{#each code.split("\n") as line,i}{i ? "\n" : ""}<span class:kcomment={line.trimStart().startsWith("#")} class:kpath={line.startsWith("[")}>{line}</span>{/each}</pre>
    </div>
</div>
