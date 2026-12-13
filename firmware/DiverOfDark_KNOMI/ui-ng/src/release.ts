import semver from "semver";

export const repository = "Solismuchengxue/Solis_Knomi";
export const repoUrl = "https://github.com/" + repository;
const key = repository + ":latest";

export async function latestUpdate(current: string, request = fetch, storage?: Storage) {
    try {
        const cache = storage ?? window.localStorage;
        const entry = JSON.parse(cache.getItem(key) || "null");
        let tag = entry?.expiry > Date.now() ? entry.tag : null;
        if (!tag) {
            const response = await request("https://api.github.com/repos/" + repository + "/releases/latest");
            if (!response.ok) return "";
            tag = (await response.json()).tag_name;
        }
        if (typeof tag !== "string" || !semver.valid(tag) || !semver.valid(current)) return "";
        if (!entry || entry.expiry <= Date.now())
            cache.setItem(key, JSON.stringify({tag, expiry: Date.now() + 3600000}));
        return semver.gt(tag, current) ? tag : "";
    } catch {
        // No external service or browser storage is required to use the local UI.
        return "";
    }
}
