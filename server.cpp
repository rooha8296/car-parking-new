
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <ctime>
#include <iomanip>
#include <cctype>
#include <mutex>
#include <vector>
#include <filesystem>

#include "httplib.h"

using namespace std;
using namespace httplib;
namespace fs = std::filesystem;

// ================= CONSTANTS =================

const int TOTAL_SLOTS = 100;
const int RATE_PER_HOUR = 5;

const string DATA_DIR = "data/";
const string RECORD_FILE = DATA_DIR + "parking_records.txt";
const string STATE_FILE = DATA_DIR + "parked_now.txt";

// ================= STRUCTURES =================

struct Time {
    int hour = 0;
    int minute = 0;
};

struct Customer {
    string name;
    string vehicleNo;
    string vehicleType;
    Time timeIn;
    bool occupied = false;
};

Customer slots[TOTAL_SLOTS];

mutex dataMutex;

// ================= FUNCTION PROTOTYPES =================

void initSlots();
void loadState();
void saveState();
void logRecord(const string& line);

int findFreeSlot();
int findByVehicle(const string& vno);
int toMinutes(Time t);
int calculateBill(Time in, Time out);
int durationMinutes(Time in, Time out);

bool parseInt(const string& value, int& result);
bool readRequestTime(const Request& req, Time& t);

string trim(string s);
string normalize(string s);
string timeText(Time t);
string today();
string jsonEscape(const string& value);
string jsonError(const string& message);
string readFile(const string& path);

void serveFile(
    const string& path,
    const string& contentType,
    Response& res
);

// ================= TEXT FUNCTIONS =================

string trim(string s) {
    size_t start = s.find_first_not_of(" \t\r\n");

    if (start == string::npos) {
        return "";
    }

    size_t end = s.find_last_not_of(" \t\r\n");

    return s.substr(start, end - start + 1);
}

string normalize(string s) {
    s = trim(s);

    for (char& c : s) {
        c = static_cast<char>(
            toupper(static_cast<unsigned char>(c))
        );
    }

    return s;
}

string timeText(Time t) {
    ostringstream out;

    out << setfill('0')
        << setw(2) << t.hour
        << ":"
        << setw(2) << t.minute;

    return out.str();
}

string today() {
    time_t now = time(nullptr);

    tm utc{};

#ifdef _WIN32
    gmtime_s(&utc, &now);
#else
    gmtime_r(&now, &utc);
#endif

    char buffer[16];

    strftime(
        buffer,
        sizeof(buffer),
        "%Y-%m-%d",
        &utc
    );

    return string(buffer);
}

// ================= JSON FUNCTIONS =================

string jsonEscape(const string& value) {
    string out;

    for (unsigned char c : value) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;

            case '\\':
                out += "\\\\";
                break;

            case '\b':
                out += "\\b";
                break;

            case '\f':
                out += "\\f";
                break;

            case '\n':
                out += "\\n";
                break;

            case '\r':
                out += "\\r";
                break;

            case '\t':
                out += "\\t";
                break;

            default:
                if (c < 0x20) {
                    const char* hex = "0123456789abcdef";

                    out += "\\u00";
                    out += hex[(c >> 4) & 0x0f];
                    out += hex[c & 0x0f];
                }
                else {
                    out += static_cast<char>(c);
                }
        }
    }

    return out;
}

string jsonError(const string& message) {
    return
        "{\"success\":false,\"message\":\"" +
        jsonEscape(message) +
        "\"}";
}

// ================= INPUT VALIDATION =================

bool parseInt(const string& value, int& result) {
    if (value.empty()) {
        return false;
    }

    try {
        size_t used = 0;

        result = stoi(value, &used);

        return used == value.size();
    }
    catch (...) {
        return false;
    }
}

bool readRequestTime(const Request& req, Time& t) {
    if (!req.has_param("hour") ||
        !req.has_param("minute")) {
        return false;
    }

    int hour = 0;
    int minute = 0;

    if (!parseInt(req.get_param_value("hour"), hour)) {
        return false;
    }

    if (!parseInt(req.get_param_value("minute"), minute)) {
        return false;
    }

    if (hour < 0 || hour > 23 ||
        minute < 0 || minute > 59) {
        return false;
    }

    t = {hour, minute};

    return true;
}

// ================= FILE HANDLING =================

void logRecord(const string& line) {
    ofstream out(RECORD_FILE, ios::app);

    if (out) {
        out << line << '\n';
    }
    else {
        cerr << "Could not write parking record." << endl;
    }
}

void saveState() {
    ofstream out(STATE_FILE);

    if (!out) {
        cerr << "Could not save parking state." << endl;
        return;
    }

    for (int i = 0; i < TOTAL_SLOTS; i++) {
        if (slots[i].occupied) {
            out
                << (i + 1) << "|"
                << slots[i].name << "|"
                << slots[i].vehicleNo << "|"
                << slots[i].vehicleType << "|"
                << slots[i].timeIn.hour << "|"
                << slots[i].timeIn.minute
                << '\n';
        }
    }
}

void loadState() {
    ifstream in(STATE_FILE);

    if (!in) {
        return;
    }

    string line;

    while (getline(in, line)) {
        stringstream ss(line);

        vector<string> fields;
        string field;

        while (getline(ss, field, '|')) {
            fields.push_back(field);
        }

        if (fields.size() < 5) {
            continue;
        }

        int slotNumber = 0;
        int hour = 0;
        int minute = 0;

        string name = fields[1];
        string vno = fields[2];
        string vehicleType = "Car";

        // New format:
        // slot|name|vehicle|type|hour|minute

        if (fields.size() >= 6) {
            vehicleType = fields[3];

            if (!parseInt(fields[4], hour) ||
                !parseInt(fields[5], minute)) {
                continue;
            }
        }
        // Old format:
        // slot|name|vehicle|hour|minute

        else {
            if (!parseInt(fields[3], hour) ||
                !parseInt(fields[4], minute)) {
                continue;
            }
        }

        if (!parseInt(fields[0], slotNumber)) {
            continue;
        }

        int index = slotNumber - 1;

        if (index < 0 || index >= TOTAL_SLOTS ||
            vno.empty() ||
            hour < 0 || hour > 23 ||
            minute < 0 || minute > 59) {
            continue;
        }

        slots[index].name = name;
        slots[index].vehicleNo = normalize(vno);
        slots[index].vehicleType = vehicleType;
        slots[index].timeIn = {hour, minute};
        slots[index].occupied = true;
    }
}

// ================= PARKING FUNCTIONS =================

void initSlots() {
    for (int i = 0; i < TOTAL_SLOTS; i++) {
        slots[i] = Customer{};
    }
}

int findFreeSlot() {
    for (int i = 0; i < TOTAL_SLOTS; i++) {
        if (!slots[i].occupied) {
            return i;
        }
    }

    return -1;
}

int findByVehicle(const string& vno) {
    for (int i = 0; i < TOTAL_SLOTS; i++) {
        if (slots[i].occupied &&
            slots[i].vehicleNo == vno) {
            return i;
        }
    }

    return -1;
}

int toMinutes(Time t) {
    return t.hour * 60 + t.minute;
}

int durationMinutes(Time in, Time out) {
    int total = toMinutes(out) - toMinutes(in);

    // Allow a vehicle to leave after midnight.
    if (total < 0) {
        total += 24 * 60;
    }

    return total;
}

// ================= BILL CALCULATION =================

int calculateBill(Time in, Time out) {
    int totalMinutes = durationMinutes(in, out);

    int hours = totalMinutes / 60;

    if (totalMinutes % 60 != 0) {
        hours++;
    }

    if (hours < 1) {
        hours = 1;
    }

    return hours * RATE_PER_HOUR;
}

// ================= WEBSITE FILE SERVING =================

string readFile(const string& path) {
    ifstream file(path, ios::binary);

    if (!file) {
        return "";
    }

    ostringstream contents;

    contents << file.rdbuf();

    return contents.str();
}

void serveFile(
    const string& path,
    const string& contentType,
    Response& res
) {
    string contents = readFile(path);

    if (contents.empty()) {
        res.status = 404;

        res.set_content(
            "File not found: " + path,
            "text/plain"
        );

        return;
    }

    res.set_content(contents, contentType);
}

// ==========================================================
// MAIN FUNCTION
// ==========================================================

int main() {
    fs::create_directories(DATA_DIR);

    initSlots();
    loadState();

    Server server;

    // ================= FRONTEND ROUTES =================

    server.Get("/", [](const Request&, Response& res) {
        serveFile(
            "index.html",
            "text/html; charset=utf-8",
            res
        );
    });

    server.Get("/index.html",
        [](const Request&, Response& res) {
            serveFile(
                "index.html",
                "text/html; charset=utf-8",
                res
            );
        }
    );

    server.Get("/style.css",
        [](const Request&, Response& res) {
            serveFile(
                "style.css",
                "text/css; charset=utf-8",
                res
            );
        }
    );

    server.Get("/styles.css",
        [](const Request&, Response& res) {
            serveFile(
                "style.css",
                "text/css; charset=utf-8",
                res
            );
        }
    );

    server.Get("/app.js",
        [](const Request&, Response& res) {
            serveFile(
                "app.js",
                "application/javascript; charset=utf-8",
                res
            );
        }
    );

    // ================= HEALTH CHECK =================

    server.Get("/api/health",
        [](const Request&, Response& res) {
            res.set_content(
                "{\"success\":true,"
                "\"message\":\"Car Parking server is running\"}",
                "application/json"
            );
        }
    );

    // ================= PARK VEHICLE =================

    server.Post("/api/park",
        [](const Request& req, Response& res) {

            if (!req.has_param("name") ||
                !req.has_param("vehicleNo")) {

                res.status = 400;

                res.set_content(
                    jsonError(
                        "Please provide customer name and vehicle number."
                    ),
                    "application/json"
                );

                return;
            }

            string name = trim(req.get_param_value("name"));

            string vno =
                normalize(req.get_param_value("vehicleNo"));

            string vehicleType = "Car";

            if (req.has_param("vehicleType")) {
                vehicleType =
                    trim(req.get_param_value("vehicleType"));
            }

            for (char& c : name) {
                if (c == '|') c = ' ';
            }

            for (char& c : vehicleType) {
                if (c == '|') c = ' ';
            }

            Time inTime;

            if (name.empty() || vno.empty()) {
                res.status = 400;

                res.set_content(
                    jsonError(
                        "Name and vehicle number cannot be empty."
                    ),
                    "application/json"
                );

                return;
            }

            if (name.size() > 50 ||
                vno.size() > 20 ||
                vehicleType.size() > 30) {

                res.status = 400;

                res.set_content(
                    jsonError("One or more input values are too long."),
                    "application/json"
                );

                return;
            }

            if (!readRequestTime(req, inTime)) {
                res.status = 400;

                res.set_content(
                    jsonError("Enter a valid hour and minute."),
                    "application/json"
                );

                return;
            }

            lock_guard<mutex> lock(dataMutex);

            if (findByVehicle(vno) != -1) {
                res.status = 409;

                res.set_content(
                    jsonError("This vehicle is already parked."),
                    "application/json"
                );

                return;
            }

            int slot = findFreeSlot();

            if (slot == -1) {
                res.status = 409;

                res.set_content(
                    jsonError("Parking is full."),
                    "application/json"
                );

                return;
            }

            slots[slot].name = name;
            slots[slot].vehicleNo = vno;
            slots[slot].vehicleType = vehicleType;
            slots[slot].timeIn = inTime;
            slots[slot].occupied = true;

            logRecord(
                "PARKED | " + today() +
                " | Slot " + to_string(slot + 1) +
                " | " + name +
                " | " + vno +
                " | " + vehicleType +
                " | In " + timeText(inTime)
            );

            saveState();

            string response =
                "{\"success\":true,"
                "\"message\":\"Vehicle parked successfully.\","
                "\"slot\":" + to_string(slot + 1) + "}";

            res.set_content(response, "application/json");
        }
    );

    // ================= REMOVE VEHICLE =================

    server.Post("/api/remove",
        [](const Request& req, Response& res) {

            if (!req.has_param("vehicleNo")) {
                res.status = 400;

                res.set_content(
                    jsonError("Please provide a vehicle number."),
                    "application/json"
                );

                return;
            }

            string vno =
                normalize(req.get_param_value("vehicleNo"));

            Time outTime;

            if (vno.empty() ||
                !readRequestTime(req, outTime)) {

                res.status = 400;

                res.set_content(
                    jsonError(
                        "Provide a vehicle number and valid time."
                    ),
                    "application/json"
                );

                return;
            }

            lock_guard<mutex> lock(dataMutex);

            int slot = findByVehicle(vno);

            if (slot == -1) {
                res.status = 404;

                res.set_content(
                    jsonError("Vehicle not found."),
                    "application/json"
                );

                return;
            }

            Time inTime = slots[slot].timeIn;

            int minutes = durationMinutes(inTime, outTime);

            if (minutes == 0) {
                res.status = 400;

                res.set_content(
                    jsonError(
                        "Entry and exit time cannot be the same."
                    ),
                    "application/json"
                );

                return;
            }

            string customerName = slots[slot].name;
            string vehicleType = slots[slot].vehicleType;

            int amount = calculateBill(inTime, outTime);

            logRecord(
                "LEFT | " + today() +
                " | Slot " + to_string(slot + 1) +
                " | " + customerName +
                " | " + vno +
                " | " + vehicleType +
                " | In " + timeText(inTime) +
                " | Out " + timeText(outTime) +
                " | Bill Rs " + to_string(amount)
            );

            slots[slot] = Customer{};

            saveState();

            ostringstream json;

            json
                << "{\"success\":true,"
                << "\"message\":\"Vehicle removed successfully.\","
                << "\"name\":\""
                << jsonEscape(customerName) << "\","
                << "\"vehicleNo\":\""
                << jsonEscape(vno) << "\","
                << "\"vehicleType\":\""
                << jsonEscape(vehicleType) << "\","
                << "\"slot\":" << (slot + 1) << ","
                << "\"timeIn\":\"" << timeText(inTime) << "\","
                << "\"timeOut\":\"" << timeText(outTime) << "\","
                << "\"durationMinutes\":" << minutes << ","
                << "\"amount\":" << amount
                << "}";

            res.set_content(json.str(), "application/json");
        }
    );

    // ================= SEARCH VEHICLE =================

    server.Get("/api/search",
        [](const Request& req, Response& res) {

            if (!req.has_param("vehicleNo")) {
                res.status = 400;

                res.set_content(
                    jsonError("Please provide a vehicle number."),
                    "application/json"
                );

                return;
            }

            string vno =
                normalize(req.get_param_value("vehicleNo"));

            lock_guard<mutex> lock(dataMutex);

            int slot = findByVehicle(vno);

            if (slot == -1) {
                res.status = 404;

                res.set_content(
                    "{\"success\":true,"
                    "\"found\":false,"
                    "\"message\":\"Vehicle not found.\"}",
                    "application/json"
                );

                return;
            }

            ostringstream json;

            json
                << "{\"success\":true,"
                << "\"found\":true,"
                << "\"slot\":" << (slot + 1) << ","
                << "\"name\":\""
                << jsonEscape(slots[slot].name) << "\","
                << "\"vehicleNo\":\""
                << jsonEscape(slots[slot].vehicleNo) << "\","
                << "\"vehicleType\":\""
                << jsonEscape(slots[slot].vehicleType) << "\","
                << "\"timeIn\":\""
                << timeText(slots[slot].timeIn) << "\""
                << "}";

            res.set_content(json.str(), "application/json");
        }
    );

    // ================= VIEW SAVED RECORDS =================

    server.Get("/api/records",
        [](const Request&, Response& res) {

            lock_guard<mutex> lock(dataMutex);

            ifstream in(RECORD_FILE);

            string line;

            ostringstream json;

            json << "{\"success\":true,\"records\":[";

            bool first = true;

            while (getline(in, line)) {
                if (!first) {
                    json << ",";
                }

                first = false;

                json << "\""
                     << jsonEscape(line)
                     << "\"";
            }

            json << "]}";

            res.set_content(json.str(), "application/json");
        }
    );

    // ================= GET PARKING SLOTS =================

    server.Get("/api/slots",
        [](const Request&, Response& res) {

            lock_guard<mutex> lock(dataMutex);

            int occupiedCount = 0;

            ostringstream json;

            json
                << "{\"success\":true,"
                << "\"total\":" << TOTAL_SLOTS
                << ",\"slots\":[";

            for (int i = 0; i < TOTAL_SLOTS; i++) {

                if (slots[i].occupied) {
                    occupiedCount++;
                }

                if (i > 0) {
                    json << ",";
                }

                json
                    << "{\"slot\":" << (i + 1)
                    << ",\"occupied\":"
                    << (slots[i].occupied ? "true" : "false")
                    << ",\"name\":\""
                    << jsonEscape(slots[i].name)
                    << "\",\"vehicleNo\":\""
                    << jsonEscape(slots[i].vehicleNo)
                    << "\",\"vehicleType\":\""
                    << jsonEscape(slots[i].vehicleType)
                    << "\",\"timeIn\":\""
                    << (slots[i].occupied
                        ? timeText(slots[i].timeIn) : "")
                    << "\"}";
            }

            json
                << "],\"occupied\":" << occupiedCount
                << ",\"free\":"
                << (TOTAL_SLOTS - occupiedCount)
                << "}";

            res.set_content(json.str(), "application/json");
        }
    );

    // ================= START SERVER =================

    cout << endl;
    cout << "========================================" << endl;
    cout << "     CAR PARKING MANAGEMENT SYSTEM" << endl;
    cout << "========================================" << endl;
    cout << "Server running on port 8080." << endl;
    cout << "Frontend files: project root" << endl;
    cout << "Data folder: " << DATA_DIR << endl;
    cout << "Hourly rate: Rs " << RATE_PER_HOUR << endl;
    cout << "Open forwarded port 8080 in Codespaces." << endl;
    cout << "========================================" << endl;

    if (!server.listen("0.0.0.0", 8080)) {
        cerr << "ERROR: Could not start server on port 8080."
             << endl;

        return 1;
    }

    return 0;
}