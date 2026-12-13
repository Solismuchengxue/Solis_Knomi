<script lang="ts">
    import prettyBytes from "pretty-bytes";
    import icons from "../status-icons.json";
    import type { groups } from "../theme";
    import { locale } from "../locale";
    import { repoUrl } from "../release";
    export let entry: typeof groups[number][number];
    export let size: number;
    export let available: number;
    export let notice: (text:string) => void;
    export let load: () => Promise<void>;
    export let busy = false;

    let picker: HTMLInputElement;
    let dialog: HTMLDialogElement;
    let revision = 0;
    $: zh = $locale === "zh";
    $: [title, desc] = entry[$locale];
    $: file = entry.name;
    $: icon = (icons as Record<string,string>)[file];
    $: custom = size > 0;
    $: src = custom ? "/fs/" + file + "?" + revision :
        icon ? "data:image/svg+xml," + encodeURIComponent(icon) : "";

    async function change(upload?: File) {
        if (busy || (!upload && (!icon || !custom))) return;
        dialog.close();
        busy = true;
        const body = new FormData();
        body.append("filename",file);
        try {
            if (upload) {
                if (upload.size > available) {
                    notice(zh ? "空间不足，无法安全替换" : "Not enough space for a safe replacement");
                    return;
                }
                const bytes = new Uint8Array(await upload.slice(0,10).arrayBuffer());
                if (bytes.length !== 10 || !/^GIF8[79]a/.test(String.fromCharCode(...bytes)) ||
                    bytes[7] || bytes[9] || !bytes[6] || !bytes[8] || bytes[6]>240 || bytes[8]>240) {
                    notice(zh ? "请选择不超过 240 × 240 的 GIF" : "Select a GIF up to 240 × 240");
                    return;
                }
                const image = new Image();
                image.src = URL.createObjectURL(upload);
                try { await image.decode(); }
                finally { URL.revokeObjectURL(image.src); }
                body.append("size",String(upload.size));
                body.append("file",upload.slice(0,upload.size,"image/gif"),file);
            }
            const res = await fetch("/api/uploadFile",{method:upload ? "POST" : "DELETE",body});
            if (!res.ok) throw Error();
            if (upload) revision = Date.now();
            await load();
        } catch {
            notice(zh ? "操作未确认，请检查 GIF 和连接后刷新" : "Check GIF and connection, then refresh");
        } finally {
            busy = false;
            picker.value = "";
        }
    }
</script>

<div class="krow">
    <button class="kthumb" aria-label={title} disabled={busy} on:click={() => dialog.showModal()}>
        {#if src}
            <img {src} alt="" loading="lazy" class:kicon={!custom} class:krunout={!custom && file==="Runout.gif"}/>
        {:else}—{/if}
    </button>
    <div>
        <div class="kline"><b>{title}</b>
            <small class:kdefault={!custom && !!icon}>● {custom ? (zh ? "GIF 动画" : "GIF") : icon ? (zh ? "默认图标" : "Default") : (zh ? "缺失" : "Missing")}</small>
        </div>
        <div class="kdesc">{desc}{#if entry.macro}<span class="ktag">{zh ? "需宏配合" : "Macro"}</span>{/if}</div>
        <div class="kfoot">
            <span>{#if custom}<button disabled={busy} on:click={() => dialog.showModal()}>{file}</button> · {prettyBytes(size)}{:else}{file}{/if}</span>
            <input hidden type="file" accept="image/gif,.gif" bind:this={picker}
                on:change={() => {if (picker.files?.length) change(picker.files[0]);}}/>
            <button class="kedit" disabled={busy} on:click={() => picker.click()}>
                {custom ? (zh ? "替换" : "Replace") : (zh ? "上传 GIF" : "Upload GIF")}
            </button>
        </div>
    </div>
</div>
<dialog class="kpopup" bind:this={dialog} aria-label={title}>
    <b>{title}</b>
    {#if src}
        <div class="kthumb">
            <img {src} alt={file} loading="lazy" class:kicon={!custom} class:krunout={!custom && file==="Runout.gif"}/>
        </div>
    {/if}
    {#if icon && custom}
        <button class="krestore" on:click={() => change()}>{zh ? "恢复默认" : "Restore"}</button>
    {:else if !icon}
        <p><a href={repoUrl+"/blob/main/firmware/DiverOfDark_KNOMI/data/"+file} target="_blank" rel="noopener noreferrer">{zh ? "查看原图" : "View original"}</a></p>
    {/if}
    <button class="kcta kclose" on:click={() => dialog.close()}>{zh ? "关闭" : "Close"}</button>
</dialog>
