const state = {
    sortKey: "cpuPercent",
    sortDirection: -1,
    history: [],
};
let pollInFlight = false;
const elements = {
    status: document.querySelector("#status"),
    updatedAt: document.querySelector("#updatedAt"),
    cpuValue: document.querySelector("#cpuValue"),
    cpuBar: document.querySelector("#cpuBar"),
    memoryValue: document.querySelector("#memoryValue"),
    memoryBar: document.querySelector("#memoryBar"),
    loadValue: document.querySelector("#loadValue"),
    processCount: document.querySelector("#processCount"),
    coreGrid: document.querySelector("#coreGrid"),
    networkList: document.querySelector("#networkList"),
    diskList: document.querySelector("#diskList"),
    processBody: document.querySelector("#processBody"),
    chart: document.querySelector("#historyChart"),
};
const formatPercent = (value) => `${value.toFixed(1)}%`;
const formatBytes = (value) => {
    const units = ["B", "KiB", "MiB", "GiB", "TiB"];
    let scaled = value;
    let unit = 0;
    while (scaled >= 1024 && unit < units.length - 1) {
        scaled /= 1024;
        unit += 1;
    }
    return `${scaled.toFixed(unit === 0 ? 0 : 1)} ${units[unit]}`;
};
const formatRate = (value) => `${formatBytes(value)}/s`;
function setStatus(connected) {
    elements.status.textContent = connected ? "live" : "reconnecting";
    elements.status.classList.toggle("is-live", connected);
}
function renderBar(target, value) {
    target.style.width = `${Math.max(0, Math.min(100, value))}%`;
}
function renderHistory(snapshot) {
    state.history.push(snapshot);
    if (state.history.length > 90) {
        state.history.shift();
    }
    const canvas = elements.chart;
    const ratio = window.devicePixelRatio || 1;
    const width = canvas.clientWidth * ratio;
    const height = canvas.clientHeight * ratio;
    if (canvas.width !== width || canvas.height !== height) {
        canvas.width = width;
        canvas.height = height;
    }
    const ctx = canvas.getContext("2d");
    if (!ctx) {
        return;
    }
    ctx.clearRect(0, 0, width, height);
    ctx.strokeStyle = "#24313d";
    ctx.lineWidth = 1;
    for (let i = 1; i < 4; i += 1) {
        const y = (height / 4) * i;
        ctx.beginPath();
        ctx.moveTo(0, y);
        ctx.lineTo(width, y);
        ctx.stroke();
    }
    const drawLine = (selector, color) => {
        ctx.strokeStyle = color;
        ctx.lineWidth = 2 * ratio;
        ctx.beginPath();
        state.history.forEach((item, index) => {
            const x = state.history.length === 1 ? width : (index / (state.history.length - 1)) * width;
            const y = height - (Math.max(0, Math.min(100, selector(item))) / 100) * height;
            if (index === 0) {
                ctx.moveTo(x, y);
            }
            else {
                ctx.lineTo(x, y);
            }
        });
        ctx.stroke();
    };
    drawLine((item) => item.cpu.total, "#4cc9a7");
    drawLine((item) => (item.memory.used / Math.max(item.memory.total, 1)) * 100, "#f0b35a");
}
function sortedProcesses(processes) {
    return [...processes].sort((a, b) => {
        const key = state.sortKey;
        const left = a[key];
        const right = b[key];
        if (typeof left === "number" && typeof right === "number") {
            return (left - right) * state.sortDirection;
        }
        return String(left).localeCompare(String(right)) * state.sortDirection;
    });
}
function renderSnapshot(snapshot) {
    elements.updatedAt.textContent = new Date(snapshot.timestamp).toLocaleTimeString();
    elements.cpuValue.textContent = formatPercent(snapshot.cpu.total);
    renderBar(elements.cpuBar, snapshot.cpu.total);
    const memoryPercent = (snapshot.memory.used / Math.max(snapshot.memory.total, 1)) * 100;
    elements.memoryValue.textContent = `${formatBytes(snapshot.memory.used)} / ${formatBytes(snapshot.memory.total)}`;
    renderBar(elements.memoryBar, memoryPercent);
    elements.loadValue.textContent = `${snapshot.load.one.toFixed(2)} / ${snapshot.load.five.toFixed(2)} / ${snapshot.load.fifteen.toFixed(2)}`;
    elements.processCount.textContent = `${snapshot.processes.length}`;
    elements.coreGrid.replaceChildren(...snapshot.cpu.cores.map((core) => {
        const row = document.createElement("div");
        row.className = "metric-row";
        row.innerHTML = `<span>${core.name}</span><strong>${formatPercent(core.usage)}</strong><div class="mini-bar"><i style="width:${core.usage}%"></i></div>`;
        return row;
    }));
    elements.networkList.replaceChildren(...snapshot.network.map((device) => {
        const row = document.createElement("div");
        row.className = "io-row";
        row.innerHTML = `<strong>${device.name}</strong><span>RX ${formatRate(device.rxRate)}</span><span>TX ${formatRate(device.txRate)}</span>`;
        return row;
    }));
    elements.diskList.replaceChildren(...snapshot.disks.map((disk) => {
        const row = document.createElement("div");
        row.className = "io-row";
        row.innerHTML = `<strong>${disk.name}</strong><span>Read ${formatRate(disk.readRate)}</span><span>Write ${formatRate(disk.writeRate)}</span>`;
        return row;
    }));
    elements.processBody.replaceChildren(...sortedProcesses(snapshot.processes).map((process) => {
        const row = document.createElement("tr");
        const cells = [
            String(process.pid),
            process.user,
            process.state,
            formatPercent(process.cpuPercent),
            formatBytes(process.memoryBytes),
            process.command,
        ];
        cells.forEach((value, index) => {
            const cell = document.createElement("td");
            cell.textContent = value;
            if (index === 5) {
                cell.title = value;
            }
            row.appendChild(cell);
        });
        return row;
    }));
    renderHistory(snapshot);
}
async function pollSnapshot() {
    if (pollInFlight) {
        return;
    }
    pollInFlight = true;
    try {
        const response = await fetch("/api/snapshot", { cache: "no-store" });
        if (!response.ok) {
            throw new Error(`HTTP ${response.status}`);
        }
        renderSnapshot(await response.json());
        setStatus(true);
    }
    catch {
        setStatus(false);
    }
    finally {
        pollInFlight = false;
    }
}
document.querySelectorAll("[data-sort]").forEach((button) => {
    button.addEventListener("click", () => {
        const key = button.dataset.sort;
        if (state.sortKey === key) {
            state.sortDirection *= -1;
        }
        else {
            state.sortKey = key;
            state.sortDirection = key === "command" ? 1 : -1;
        }
    });
});
void pollSnapshot();
window.setInterval(() => void pollSnapshot(), 1000);
