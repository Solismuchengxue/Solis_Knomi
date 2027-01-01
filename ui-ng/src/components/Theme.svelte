<script lang="ts">
    import { onMount } from "svelte";
    import prettyBytes from "pretty-bytes";
    import { groups } from "../theme";
    import ThemeFile from "./ThemeFile.svelte";
    import { locale } from "../locale";
    import { t } from "../i18n";

    export let accentColor: string;
    export let backgroundColor: string;
    export let notice: (text:string) => void;
    export let busy = false;
    let group = 0;
    let data: {total:number; used:number; files:{name:string; size:number}[]} | null = null;
    let failed = false;
    $: zh = $locale === "zh";

    async function load() {
        failed = false;
        try {
            const res = await fetch("/api/listFiles", {cache:"no-store"});
            if (!res.ok) throw Error();
            data = await res.json();
        } catch { failed = true; }
    }
    onMount(load);

    async function save() {
        if (busy) return;
        busy = true;
        const body = new FormData();
        body.append("accentColor",accentColor);
        body.append("backgroundColor",backgroundColor);
        try {
            const res = await fetch("/api/themeConfig", {method:"POST",body});
            if (!res.ok) throw Error();
            notice(zh ? "已保存" : "Saved");
        } catch { notice(zh ? "保存失败" : "Save failed"); }
        finally { busy = false; }
    }
</script>

<div data-panel="theme">
    <div class="kcolors">
        <label>{t("ui_bg_color",$locale)}<input type="color" bind:value={backgroundColor} disabled={busy}/></label>
        <label>{t("ui_accent_color",$locale)}<input type="color" bind:value={accentColor} disabled={busy}/></label>
        <button class="kcta" disabled={busy} on:click={save}>{t("save",$locale)}</button>
    </div>
    {#if failed}
        <button on:click={load}>{zh ? "读取失败，重试" : "Read failed. Retry"}</button>
    {:else if data}
        <div class="kusage">
            <span>{t("used_space",$locale)} <b>{prettyBytes(data.used)}</b> / {prettyBytes(data.total)}</span>
            <b>{Math.round(100*data.used/(data.total||1))}%</b>
        </div>
        <progress id="kspace" value={data.used} max={data.total||1} aria-label={t("used_space",$locale)}></progress>
        <div class="ktabs">
            {#each (zh ? ["打印状态","设备动作","系统状态"] : ["Printing","Actions","System"]) as label,i}
                <button aria-pressed={group===i} disabled={busy} on:click={() => group = i}>{label}</button>
            {/each}
        </div>
        {#key group}
            <div id="klist">
                {#each groups[group] as entry (entry.name)}
                    <ThemeFile {entry} bind:busy {notice} {load} available={data.total-data.used-8192}
                        size={data.files.find(file => file.name === entry.name)?.size ?? -1}/>
                {/each}
            </div>
        {/key}
    {:else}
        {t("loading",$locale)}
    {/if}
</div>
