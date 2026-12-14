# 🚗 Car Parking Management System

A web-based Car Parking Management System developed using **HTML, CSS, JavaScript, and C++**. The application helps manage vehicle parking operations, including vehicle entry, exit, parking slot allocation, vehicle searching, and parking fee calculation.

## ✨ Features

- **Vehicle Entry:** Register vehicles and assign available parking slots.
- **Vehicle Exit:** Remove parked vehicles and calculate parking fees.
- **Automatic Slot Allocation:** Assign parking slots to incoming vehicles.
- **Vehicle Search:** Search for parked vehicles using their registration number.
- **Parking Reports:** View daily parking records and reports.
- **Fee Calculation:** Calculate parking charges based on parking duration.
- **User-Friendly Interface:** Simple and responsive web interface.

## 🛠️ Technologies Used

- HTML5
- CSS3
- JavaScript
- C++
- HTTP Server Library (`httplib.h`)
- Text File-Based Data Storage

## 📁 Project Structure

```text
car-parking-new/
│
├── data/                # Application data
├── app.js               # Frontend JavaScript functionality
├── index.html           # Main webpage
├── style.css            # Website styling
├── server.cpp           # C++ backend server
├── httplib.h            # HTTP library
├── parking_data.txt     # Parking records
└── parking_server       # Server executable (if included)
```

## ⚙️ Requirements

- C++ compiler (GCC or MinGW)
- Modern web browser
- Internet connection is not required for local operation, provided all dependencies are available.

## 🚀 Installation and Setup

### 1. Clone the Repository

```bash
git clone https://github.com/rooha8296/car-parking-new.git
```

### 2. Open the Project

```bash
cd car-parking-new
```

### 3. Compile the C++ Server

Use a compatible C++ compiler to compile `server.cpp`.

### 4. Start the Server

Run the compiled server executable.

### 5. Open the Application

Open the application in your web browser using the local server address and port configured in the C++ server.

## 💻 How to Use

1. Open the Car Parking Management System.
2. Enter the vehicle registration number.
3. Select the vehicle type.
4. Register the vehicle to receive a parking slot.
5. Search for vehicles using their registration numbers.
6. Process vehicle exits to calculate parking charges.
7. View parking records and daily reports.

## 📊 Data Management

The application uses file-based storage to maintain parking information. Parking records are stored in `parking_data.txt` and the `data/` directory.

## 🎯 Project Objective

The main objective of this project is to simplify parking management by providing an organized system for vehicle registration, parking slot allocation, vehicle tracking, and fee calculation.

## 👨‍💻 Author

**Rooha8296**

GitHub: [@rooha8296](https://github.com/rooha8296)

## 📜 License

This project is available for educational and learning purposes. Please check the repository for licensing information before redistribution.
