<script lang="ts">
    import { onMount } from "svelte";
    export let lang: "en" | "zh" = "en";
    export let locked = false;
    export let busy = false;
    let configured: boolean | null = null;
    let password = "";
    let confirmation = "";
    let failed = false;
    onMount(async () => {
        try {
            const response = await fetch("/api/auth/status", { cache: "no-store" });
            if (!response.ok) { failed = true; return; }
            configured = (await response.json()).configured;
        } catch { failed = true; }
    });
    async function save() {
        if (busy || locked || configured === null) return;
        const bytes = new TextEncoder().encode(password).length;
        failed = false;
        if (password !== confirmation || bytes < 8 || bytes > 128) { failed = true; return; }
        busy = true;
        try {
            const response = await fetch("/api/auth/password", {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ password }),
            });
            password = "";
            confirmation = "";
            if (response.ok) window.location.reload();
            else failed = true;
        } catch { password = ""; confirmation = ""; failed = true; }
        finally { busy = false; }
    }
</script>

<form class="ksection" on:submit|preventDefault={save}>
    <h3>{lang === "zh" ? (configured ? "修改管理员密码" : "设置管理员密码") : (configured ? "Change administrator password" : "Set administrator password")}</h3>
    <p>{lang === "zh" ? "用户名固定为 admin，保存后请用新密码重新登录。" : "Use admin and the new password to sign in after saving."}</p>
    <label class="kfield">
        <span>{lang === "zh" ? "新密码（8–128 UTF-8 字节）" : "New password (8–128 UTF-8 bytes)"}</span>
        <input id="kpass" type="password" autocomplete="new-password" maxlength="128" required bind:value={password} disabled={busy || locked || configured === null} />
    </label>
    <label class="kfield">
        <span>{lang === "zh" ? "再次输入新密码" : "Confirm new password"}</span>
        <input type="password" autocomplete="new-password" maxlength="128" required bind:value={confirmation} disabled={busy || locked || configured === null} />
    </label>
    {#if failed}<p role="alert">{lang === "zh" ? "未保存：请检查两次密码、长度和连接后重试。" : "Not saved: check matching passwords, length and connection, then retry."}</p>{/if}
    <button class="kcta" type="submit" disabled={busy || locked || configured === null}>{lang === "zh" ? "保存密码" : "Save password"}</button>
</form>
