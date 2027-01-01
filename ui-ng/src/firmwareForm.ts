import SparkMD5 from "spark-md5";

export function uploadResult(status: number) {
    if (status === 200) return "received";
    if ([400, 401, 409].includes(status)) return "rejected";
    return "unknown";
}

export async function firmwareForm(file: File, kind: string) {
    const form = new FormData();
    form.append("MD5", SparkMD5.ArrayBuffer.hash(await file.arrayBuffer()));
    form.append("size", String(file.size));
    form.append(kind, file, kind);
    return form;
}
