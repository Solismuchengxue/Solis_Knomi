<script lang="ts">
    import { onMount } from "svelte";
    import voronLogo from "./assets/voron.svg";
    import { firmwareForm, uploadResult } from "./firmwareForm";
    import Theme from "./components/Theme.svelte";
    import Password from "./components/Password.svelte";
    import Macros from "./components/Macros.svelte";
    import { latestUpdate, repoUrl, repository } from "./release";
    import { locale } from "./locale";
    import { t } from "./i18n";

    const pages = ["setup", "update", "theme", "macro"];
    function currentPage() {
        const name = location.hash.split("/")[1];
        return pages.includes(name) ? name : "setup";
    }
    let page = currentPage();
    let revealed = false, focused = false, ready = false, failed = false;
    let isSaving = false, authBusy = false, themeBusy = false;
    let ssid = "", pass = "", ip = "", hostname = "", printProgressMethod = "";
    let skipStandbyAlternation = false;
    let firmwareVersion = "", availableUpdate = "", appOnly = false;
    let backgroundColor = "", accentColor = "";
    let networks: {name:string; signal:number}[] = [];
    let message = "", timer: number;
    let otaProgress = false, otaSuccess = false, unknownOutcome = false;
    let otaPercentage = 0, otaError = "";
    let selectedFile: File | null = null;
    let fileinput: HTMLInputElement;
    $: zh = $locale === "zh";
    $: locked = isSaving || authBusy || themeBusy || otaProgress || otaSuccess || unknownOutcome;

    function changePage() {
        if (locked) {
            history.replaceState(null, "", "#/" + page);
            return;
        }
        revealed = focused = false;
        message = "";
        page = currentPage();
        if (page === "setup" && ready) scan();
    }

    function notice(text: string) {
        message = text;
        window.clearTimeout(timer);
        timer = window.setTimeout(() => message = "", 2600);
    }

    let scanning = false;
    async function scan() {
        if (page !== "setup" || locked || scanning) return;
        scanning = true;
        try {
            const res = await fetch("/api/scanWifi");
            if (res.ok) networks = await res.json() || [];
        } catch { networks = []; }
        finally { scanning = false; }
    }

    onMount(() => {
        let stopped = false, interval = 0, retry = 0;
        let socket: WebSocket | undefined;
        function connect() {
            if (stopped || otaSuccess || unknownOutcome) return;
            socket = new WebSocket("ws://" + location.host + "/ws");
            socket.onclose = () => { if (!stopped) retry = window.setTimeout(connect, 2000); };
        }
        async function load() {
            const res = await fetch("/api/status", { cache:"no-store" });
            if (!res.ok) throw Error();
            const json = await res.json();
            if (stopped) return;
            ({ssid,pass,ip,hostname,firmwareVersion,appOnly,printProgressMethod,skipStandbyAlternation} = json);
            const color = (hex:string) => "#" + hex.replace(/^#/,"").padStart(6,"0");
            backgroundColor = color(json.backgroundColor);
            accentColor = color(json.accentColor);
            ready = true;
            latestUpdate(firmwareVersion).then(tag => availableUpdate = tag);
            connect();
            scan();
            interval = window.setInterval(scan, 10000);
        }
        load().catch(() => failed = true);
        return () => {
            stopped = true;
            socket?.close();
            window.clearInterval(interval);
            window.clearTimeout(timer);
            window.clearTimeout(retry);
        };
    });

    async function saveSetup() {
        if (locked) return;
        isSaving = true;
        revealed = false;
        const data = new FormData();
        data.append("ssid", ssid);
        data.append("pass", pass);
        data.append("klipper", ip);
        data.append("printProgressMethod", printProgressMethod);
        data.append(
            "skipStandbyAlternation",
            skipStandbyAlternation.toString(),
        );
        data.append("hostname", hostname);

        try {
            const res = await fetch("/api/configwifi", {method:"POST", body:data});
            if (!res.ok) throw Error();
            notice(t("submit_success",$locale));
        } catch { notice(zh ? "未确认保存，请检查连接" : "Check connection and settings"); }
        finally { isSaving = false; }
    }

    async function otaUpdate() {
        if (!selectedFile || !appOnly || locked) return;
        otaError = "";
        otaProgress = true;
        otaPercentage = 0;
        const request = new XMLHttpRequest();
        function finish(status: number) {
            const result = uploadResult(status);
            unknownOutcome = result === "unknown";
            otaSuccess = result === "received";
            if (result === "rejected") otaError = "HTTP " + status;
            otaProgress = false;
        }
        request.onload = () => finish(request.status);
        request.onerror = request.onabort = request.ontimeout = () => finish(0);
        request.upload.onprogress = e => {
            if (e.lengthComputable) otaPercentage = Math.trunc((e.loaded / e.total) * 100);
        };
        try {
            const body = await firmwareForm(selectedFile, "firmware");
            request.open("POST", "/update");
            request.send(body);
        } catch { finish(0); }
    }
</script>

<svelte:window on:hashchange={changePage} />
<div id="ksolis" lang={$locale}>
<div class="kphone">
    <nav class="ktop" aria-label="KNOMI">
        {@html voronLogo}
        {#each pages as key}
            <button data-page={key} aria-current={key === page ? "page" : undefined}
                disabled={locked && key !== page} on:click={() => location.hash = "/" + key}>{t("nav_"+key,$locale)}</button>
        {/each}
        <button id="klang" on:click={() => $locale = zh ? "en" : "zh"}>{zh ? "English" : "中文"}</button>
    </nav>
    {#key page}
    <main class="kbody">
        {#if failed}
            <button class="kchoose" on:click={() => location.reload()}>{zh ? "连接失败，重新加载" : "Connection failed. Reload"}</button>
        {:else if !ready}
            {t("loading",$locale)}
        {:else if page === "setup"}
            <form data-panel="setup" on:submit|preventDefault={saveSetup}>
                <div class="kfield">
                    <label for="kssid">WiFi SSID</label>
                    <input id="kssid" type="text" bind:value={ssid} disabled={locked} autocomplete="off"
                        on:focus={() => {focused = true; if(!networks.length) scan();}}
                        on:blur={() => focused = false}/>
                    {#if focused && networks.length}
                        <div class="knet">
                        {#each networks as network}
                            <button type="button" on:mousedown|preventDefault
                                on:click={() => {ssid = network.name; focused = false;}}>
                                {network.name} <small>{network.signal} dBm</small>
                            </button>
                        {/each}
                        </div>
                    {/if}
                </div>
                <div class="kfield">
                    <label for="kwifi">{t("wifi_pass",$locale)}</label>
                    <div class="kwrap">
                        <input id="kwifi" type={revealed ? "text" : "password"} value={pass}
                            on:input={e => pass = e.currentTarget.value} disabled={locked}
                            autocomplete="off" autocapitalize="none" spellcheck="false"/>
                        <button type="button" id="keye" aria-controls="kwifi" aria-pressed={revealed}
                            aria-label={revealed ? (zh ? "隐藏 WiFi 密码" : "Hide WiFi password") : (zh ? "显示 WiFi 密码" : "Show WiFi password")}
                            on:click={() => revealed = !revealed}>
                            <svg viewBox="0 0 24 24" stroke="currentColor" stroke-width="2" fill="none" aria-hidden="true">
                                <path d="M2 12Q12 -4 22 12Q12 28 2 12Z"/><circle cx="12" cy="12" r="3"/>
                                {#if revealed}<path d="M3 3L21 21"/>{/if}
                            </svg>
                        </button>
                    </div>
                </div>
                <label class="kfield"><span>{t("klipper_ip",$locale)}</span><input disabled={locked} bind:value={ip}/></label>
                <label class="kfield"><span>{t("knomi_hostname",$locale)}</span><input disabled={locked} bind:value={hostname}/></label>
                <label class="kfield"><span>{t("progress_method",$locale)}</span>
                    <select bind:value={printProgressMethod} disabled={locked}>
                        {#each ["file-relative","file-absolute","slicer","filament"] as method}
                            <option value={method}>{t("progress_"+method.replace("-","_"),$locale)}</option>
                        {/each}
                    </select>
                </label>
                <label class="kcheck"><input type="checkbox" disabled={locked} bind:checked={skipStandbyAlternation}/>{t("skip_standby",$locale)}</label>
                <button class="kcta" id="ksave" disabled={locked}>{t("save",$locale)}</button>
            </form>
        {:else if page === "update"}
            <div data-panel="update">
                <h3>{zh ? "固件更新" : "Firmware update"}</h3>
                <div class="kfirmware">
                    <input hidden id="kfile" type="file" accept=".bin" bind:this={fileinput}
                        on:change={() => {selectedFile = fileinput.files?.[0] ?? null; otaError = "";}}/>
                    <button class="kchoose" id="kbin" disabled={locked || !appOnly} on:click={() => fileinput.click()}>
                        {selectedFile?.name || t("ota_choose",$locale)}
                    </button>
                    <button class="kcta" id="kupload" disabled={!appOnly || !selectedFile || locked} on:click={otaUpdate}>{t("ota_upload",$locale)}</button>
                </div>
                <div id="kota" role="status">
                    {#if otaProgress}
                        <p>{t("ota_progress",$locale)} {otaPercentage}%</p>
                        <progress max="100" value={otaPercentage}></progress>
                    {:else if unknownOutcome || otaSuccess}
                        <p>{t(unknownOutcome ? "ota_unknown" : "ota_success",$locale)}</p>
                        <button on:click={() => location.reload()}>{zh ? "刷新" : "Reload"}</button>
                    {:else if otaError}
                        <p>{otaError}</p>
                    {/if}
                </div>
                <Password lang={$locale} bind:busy={authBusy} locked={otaProgress || unknownOutcome || otaSuccess}/>
            </div>
        {:else if page === "macro"}
            <Macros {notice}/>
        {:else}
            <Theme bind:backgroundColor bind:accentColor bind:busy={themeBusy} {notice}/>
        {/if}
        {#if page !== "macro" && ready}
            <footer class="kfooter">
                {t("footer_version",$locale)} <b>v{firmwareVersion}</b><br/>
                GitHub: <a href={repoUrl} target="_blank" rel="noopener noreferrer">{repository}</a>
                {#if availableUpdate}
                    <br/>{t("footer_update_to",$locale)}
                    <a href={repoUrl + "/releases/tag/" + encodeURIComponent(availableUpdate)} target="_blank" rel="noopener noreferrer">{availableUpdate}</a>
                {/if}
            </footer>
        {/if}
    </main>
    {/key}
    <div class="kmessage" role="status">{message}</div>
</div>
</div>
