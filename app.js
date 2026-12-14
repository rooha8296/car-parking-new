const API = '/api';

const notice = document.querySelector('#notice');

let reportTimer = null;

// -------------------------------
// CURRENT UTC TIME
// -------------------------------

function getCurrentTime() {
    const now = new Date();

    return {
        hour: now.getUTCHours(),
        minute: now.getUTCMinutes()
    };
}

// -------------------------------
// API REQUEST
// -------------------------------

async function request(path, options = {}) {
    const response = await fetch(`${API}${path}`, options);

    let data;

    try {
        data = await response.json();
    } catch {
        throw new Error('Invalid response from server.');
    }

    if (!response.ok) {
        throw new Error(data.message || 'Request failed.');
    }

    return data;
}

// -------------------------------
// NOTIFICATION
// -------------------------------

function showNotice(message, isError = false) {
    notice.innerHTML = '';

    const box = document.createElement('div');
    box.className = `toast${isError ? ' error' : ''}`;
    box.textContent = message;

    notice.append(box);

    setTimeout(() => box.remove(), 4000);
}

// -------------------------------
// FORM DATA
// -------------------------------

function formBody(data) {
    return new URLSearchParams(data).toString();
}

// -------------------------------
// VEHICLE ENTRY
// -------------------------------

document.querySelector('#entry-form')
.addEventListener('submit', async (event) => {
    event.preventDefault();

    const formElement = event.currentTarget;
    const form = new FormData(formElement);

    const vehicleNumber = String(form.get('vehicleNumber') || '').trim();
    const vehicleType = String(form.get('vehicleType') || 'Car');
    const time = getCurrentTime();

    if (!vehicleNumber) {
        showNotice('Enter vehicle number.', true);
        return;
    }

    try {
        const record = await request('/park', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/x-www-form-urlencoded'
            },
            body: formBody({
                name: 'Customer',
                vehicleNo: vehicleNumber,
                vehicleType: vehicleType,
                hour: time.hour,
                minute: time.minute
            })
        });

        showNotice(
            `Vehicle parked successfully! Slot: ${record.slot}`
        );

        formElement.reset();

        await loadReport();
    }
    catch (error) {
        showNotice(error.message, true);
    }
});

// -------------------------------
// VEHICLE EXIT
// -------------------------------

document.querySelector('#exit-form')
.addEventListener('submit', async (event) => {
    event.preventDefault();

    const formElement = event.currentTarget;
    const form = new FormData(formElement);

    const vehicleNumber = String(form.get('vehicleNumber') || '').trim();
    const time = getCurrentTime();

    if (!vehicleNumber) {
        showNotice('Enter vehicle number.', true);
        return;
    }

    try {
        const record = await request('/remove', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/x-www-form-urlencoded'
            },
            body: formBody({
                vehicleNo: vehicleNumber,
                hour: time.hour,
                minute: time.minute
            })
        });

        showNotice(
            `Vehicle removed successfully! Total Bill: Rs ${record.amount}`
        );

        formElement.reset();

        await loadReport();
    }
    catch (error) {
        showNotice(error.message, true);
    }
});

// -------------------------------
// SEARCH VEHICLE
// -------------------------------

document.querySelector('#search-form')
.addEventListener('submit', async (event) => {
    event.preventDefault();

    const form = new FormData(event.currentTarget);
    const number = String(form.get('vehicleNumber') || '').trim();

    const container = document.querySelector('#search-results');

    try {
        const record = await request(
            `/search?vehicleNo=${encodeURIComponent(number)}`
        );

        container.replaceChildren();

        if (!record.found) {
            container.textContent = 'No vehicle found.';
            return;
        }

        const item = document.createElement('div');
        item.className = 'result-item';

        item.textContent =
            `Vehicle: ${record.vehicleNo} | ` +
            `Type: ${record.vehicleType} | ` +
            `Customer: ${record.name} | ` +
            `Slot: ${record.slot} | ` +
            `Time In: ${record.timeIn} UTC`;

        container.append(item);
    }
    catch (error) {
        container.replaceChildren();

        if (error.message === 'Vehicle not found.') {
            container.textContent = 'No vehicle found.';
        } else {
            showNotice(error.message, true);
        }
    }
});

// -------------------------------
// DAILY PARKING REPORT
// -------------------------------

function parseRecordLine(line) {
    const parts = line.split(' | ');

    if (parts.length < 6) {
        return null;
    }

    const status = parts[0];
    const date = parts[1];
    const slot = parts[2];
    const name = parts[3];
    const vehicle = parts[4];

    let vehicleType = 'Unknown';
    let entry = '';
    let exit = '';
    let fee = 'Pending';

    // New format:
    // STATUS | DATE | SLOT | NAME | VEHICLE | TYPE | IN | OUT | BILL

    if (parts[5] && parts[5].startsWith('In ')) {
        // Old format support
        entry = parts[5].replace('In ', '');

        if (status === 'LEFT') {
            exit = parts[6]?.replace('Out ', '') || '';
            fee = parts[7]?.replace('Bill Rs ', '') || '0';
        }
    } else {
        vehicleType = parts[5] || 'Unknown';
        entry = parts[6]?.replace('In ', '') || '';

        if (status === 'LEFT') {
            exit = parts[7]?.replace('Out ', '') || '';
            fee = parts[8]?.replace('Bill Rs ', '') || '0';
        }
    }

    return {
        status,
        date,
        slot,
        name,
        vehicle,
        vehicleType,
        entry,
        exit,
        fee
    };
}

async function loadReport() {
    const summary = document.querySelector('#report-summary');
    const rows = document.querySelector('#report-rows');

    try {
        const report = await request('/records');

        rows.replaceChildren();

        const now = new Date();

        const date =
            `${now.getUTCFullYear()}-` +
            `${String(now.getUTCMonth() + 1).padStart(2, '0')}-` +
            `${String(now.getUTCDate()).padStart(2, '0')}`;

        const records = new Map();

        for (const line of report.records || []) {
            const parsed = parseRecordLine(line);

            if (!parsed) continue;

            const key =
                `${parsed.date}|${parsed.slot}|${parsed.vehicle}|${parsed.entry}`;

            if (!records.has(key)) {
                records.set(key, {
                    date: parsed.date,
                    vehicle: parsed.vehicle,
                    vehicleType: parsed.vehicleType,
                    entry: parsed.entry,
                    exit: 'Still parked',
                    fee: 'Pending',
                    status: 'PARKED'
                });
            }

            const item = records.get(key);

            if (parsed.status === 'LEFT') {
                item.exit = parsed.exit;
                item.fee = parsed.fee;
                item.status = 'LEFT';
            }

            if (item.vehicleType === 'Unknown' &&
                parsed.vehicleType !== 'Unknown') {
                item.vehicleType = parsed.vehicleType;
            }
        }

        let revenue = 0;
        let visits = 0;

        const todayRecords = [...records.values()]
            .filter(record => record.date === date);

        for (const record of todayRecords) {
            const row = document.createElement('tr');

            const values = [
                record.vehicle,
                record.vehicleType,
                record.entry,
                record.exit,
                record.fee === 'Pending'
                    ? 'Pending'
                    : `Rs ${record.fee}`
            ];

            values.forEach(value => {
                const cell = document.createElement('td');
                cell.textContent = value;
                row.append(cell);
            });

            rows.append(row);

            if (record.status === 'LEFT') {
                revenue += Number(record.fee);
                visits++;
            }
        }

        summary.textContent =
            `${todayRecords.length} vehicle(s) · ` +
            `Completed visits: ${visits} · ` +
            `Revenue: Rs ${revenue}`;
    }
    catch (error) {
        summary.textContent =
            'Could not load report. Check C++ server.';

        console.error(error);
    }
}

// -------------------------------
// REFRESH REPORT BUTTON
// -------------------------------

document.querySelector('#report-button')
.addEventListener('click', loadReport);

// -------------------------------
// AUTOMATIC REPORT UPDATE
// -------------------------------

function startAutoRefresh() {
    if (reportTimer !== null) {
        clearInterval(reportTimer);
    }

    reportTimer = setInterval(() => {
        loadReport();
    }, 3000);
}

// -------------------------------
// INITIALIZATION
// -------------------------------

async function initializeApp() {
    try {
        await request('/health');
        await loadReport();

        startAutoRefresh();

        console.log('Car Parking API connected successfully.');
    }
    catch (error) {
        showNotice(
            'C++ server is not connected. Check port 8080.',
            true
        );

        console.error(error);
    }
}

initializeApp();