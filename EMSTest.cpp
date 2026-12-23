// EMSTest.cpp : This file contains the 'main' function. Program execution begins and ends there.
//

#include <iostream>
#include <iomanip>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <filesystem>

namespace fs = std::filesystem;
using namespace std;

// Custom Exception
class EMSException : public exception {
    string msg;
public:
    explicit EMSException(const string& m) : msg(m) {}
    const char* what() const noexcept override { return msg.c_str(); }
};

// Structure for User
struct User {
    string firstName, lastName, orgName, password, userID;
};

// Base Class (Inheritance & Polymorphism)
class Person {
protected:
    string id, name;
public:
    Person(const string& i = "", const string& n = "") : id(i), name(n) {}
    virtual ~Person() {}

    string getId() const { return id; }
    string getName() const { return name; }
    void setName(const string& n) { name = n; }

    virtual void display() const {
        cout << "ID: " << id << " | Name: " << name << "\n";
    }
};

// Derived Class (Encapsulation)
class Employee : public Person {
    string post;
    double salary;
public:
    Employee(const string& i, const string& n, const string& p, double s)
        : Person(i, n), post(p), salary(s) {
    }

    string getPost() const { return post; }
    double getSalary() const { return salary; }
    void setPost(const string& p) { post = p; }
    void setSalary(double s) { salary = s; }

    void display() const override {
        cout << fixed << setprecision(2)
            << "ID: " << id << " | Name: " << name
            << " | Post: " << post << " | Salary: $" << salary << "\n";
    }
};

// Manager Class
class EmployeeManager {
    fs::path dbFolder, usersFile, companyFile;
    string currentOrg;
    map<string, User> users;      // STL map
    vector<Employee*> employees;  // STL vector of pointers
    fs::path orgsFile;
    map<string, string> orgIDs; // orgName -> companyID

    // Helper: trim leading and trailing whitespace
    static string trim(const string& s) {
        size_t start = s.find_first_not_of(" \t\r\n");
        if (start == string::npos) return "";
        size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    // Helper: convert string to lowercase
    static string toLower(string s) {
        transform(s.begin(), s.end(), s.begin(),
            [](unsigned char c) { return static_cast<char>(tolower(c)); });
        return s;
    }

    // Helper: validate filename-unsafe characters for orgName
    static bool hasInvalidFilenameChars(const string& s) {
        const string invalid = "\\/:*?\"<>|";
        return s.find_first_of(invalid) != string::npos;
    }

    // Helper: strict salary parsing (rejects "500abc" and negatives)
    static double parseSalary(const string& salStr) {
        size_t idx = 0;
        double val = 0.0;
        try {
            val = stod(salStr, &idx);
        }
        catch (...) {
            throw EMSException("Salary must be a valid number.");
        }
        if (idx != salStr.length()) {
            throw EMSException("Salary must be a valid number with no extra characters.");
        }
        if (val < 0.0) {
            throw EMSException("Salary cannot be negative.");
        }
        return val;
    }

    string getInput(const string& prompt) const {
        string s;
        cout << prompt;
        getline(cin, s);
        s = trim(s);
        if (s.empty()) throw EMSException("Input cannot be empty.");
        if (s.find('|') != string::npos) throw EMSException("Input cannot contain '|'.");
        return s;
    }

    // Helper using STL iterator
    vector<Employee*>::iterator findById(const string& id) {
        for (auto it = employees.begin(); it != employees.end(); ++it) {
            if ((*it)->getId() == id) return it;
        }
        return employees.end();
    }

    void clearMemory() {
        for (Employee* e : employees) delete e;
        employees.clear();
    }

    void loadUsers() {
        ifstream in(usersFile);
        if (!in) return;
        User u;
        while (getline(in, u.userID, '|') && getline(in, u.firstName, '|') &&
            getline(in, u.lastName, '|') && getline(in, u.orgName, '|') &&
            getline(in, u.password)) {
            users[u.userID] = u;
        }
    }

    void loadOrgs() {
        ifstream in(orgsFile);
        if (!in) return;
        string org, cid;
        while (getline(in, org, '|') && getline(in, cid)) {
            orgIDs[org] = cid;
        }
    }

    void saveUsers() const {
        ofstream out(usersFile);
        if (!out) throw EMSException("Cannot save users file.");
        for (const auto& pair : users) {
            const User& u = pair.second;
            out << u.userID << "|" << u.firstName << "|" << u.lastName
                << "|" << u.orgName << "|" << u.password << "\n";
        }
    }

    void saveOrgs() const {
        ofstream out(orgsFile);
        if (!out) throw EMSException("Cannot save organizations file.");
        for (const auto& pair : orgIDs) {
            out << pair.first << "|" << pair.second << "\n";
        }
    }

    void loadEmployees() {
        clearMemory();
        ifstream in(companyFile);
        if (!in) return;

        string id, name, post, sal;
        int skipped = 0;
        while (getline(in, id, '|') && getline(in, name, '|') &&
            getline(in, post, '|') && getline(in, sal)) {
            try {
                employees.push_back(new Employee(id, name, post, parseSalary(trim(sal))));
            }
            catch (...) {
                skipped++;
            }
        }
        if (skipped > 0) {
            cout << "[Warning] Skipped " << skipped << " corrupted record(s) in "
                << companyFile.filename().string() << ".\n";
        }
    }

    void saveEmployees(bool notifyFirstTime) const {
        bool isNew = !fs::exists(companyFile);
        ofstream out(companyFile);
        if (!out) throw EMSException("Cannot save company file.");

        for (const Employee* e : employees) {
            out << e->getId() << "|" << e->getName() << "|"
                << e->getPost() << "|" << e->getSalary() << "\n";
        }
        out.close();

        if (notifyFirstTime && isNew) {
            cout << "\n[INFO] File created for the first time at:\n"
                << companyFile.string() << "\n";
        }
    }

public:
    // Constructor
    explicit EmployeeManager(const char* argv0) {
        dbFolder = fs::weakly_canonical(argv0).parent_path() / "EMS Database";
        fs::create_directories(dbFolder);
        usersFile = dbFolder / "users.txt";
        orgsFile = dbFolder / "orgs.txt";
        loadUsers();
        loadOrgs();                         
    }

    // Rule of Three: prevent accidental copying of raw pointers
    EmployeeManager(const EmployeeManager&) = delete;
    EmployeeManager& operator=(const EmployeeManager&) = delete;

    // Destructor
    ~EmployeeManager() { clearMemory(); }

    void registerUser() {
        User u;
        u.firstName = getInput("First Name: ");
        u.lastName = getInput("Last Name: ");
        u.orgName = getInput("Organization Name: ");
        if (hasInvalidFilenameChars(u.orgName)) {
            throw EMSException("Organization Name cannot contain \\ / : * ? \" < > |");
        }
        if (orgIDs.count(u.orgName)) {
            string enteredCID = getInput("Organization exists. Enter Company ID to join: ");
            if (enteredCID != orgIDs[u.orgName]) {
                throw EMSException("Invalid Company ID. Registration denied.");
            }
        }
        else {
            string cidPrefix = u.orgName.substr(0, 3);
            transform(cidPrefix.begin(), cidPrefix.end(), cidPrefix.begin(),
                [](unsigned char c) { return static_cast<char>(toupper(c)); });
            string newCID = cidPrefix + to_string(orgIDs.size() + 100);
            orgIDs[u.orgName] = newCID;
            saveOrgs();
            cout << "[INFO] New organization created. Company ID: " << newCID << "\n"
                << "(Share this ID only with authorized managers.)\n";
        }
        u.password = getInput("Password: ");

        string prefix = u.firstName.substr(0, 2) + u.lastName.substr(0, 2) + u.orgName.substr(0, 2);
        transform(prefix.begin(), prefix.end(), prefix.begin(),
            [](unsigned char c) { return static_cast<char>(toupper(c)); });
        u.userID = prefix + to_string(users.size() + 101);

        if (users.count(u.userID)) throw EMSException("User ID already exists.");

        users[u.userID] = u;
        saveUsers();
        cout << "Registered! Your User ID is: " << u.userID << "\n";
    }

    bool signIn() {
        string id = getInput("User ID: ");
        string pw = getInput("Password: ");

        if (!users.count(id)) throw EMSException("User ID not found.");
        if (users[id].password != pw) throw EMSException("Wrong password.");

        currentOrg = users[id].orgName;
        companyFile = dbFolder / (currentOrg + ".txt");
        loadEmployees();
        cout << "Welcome, " << users[id].firstName << "!\n";
        return true;
    }

    void addEmployee() {
        string id = getInput("Employee ID: ");
        if (findById(id) != employees.end()) {
            throw EMSException("Duplicate ID: Employee already exists.");
        }

        string name = getInput("Name: ");
        string post = getInput("Post: ");
        double sal = parseSalary(getInput("Salary: "));

        employees.push_back(new Employee(id, name, post, sal));
        saveEmployees(true);
        cout << "Employee added.\n";
    }

    void displayAllFromFile() const {
        ifstream in(companyFile);
        if (!in) throw EMSException("No records file exists yet for " + currentOrg);

        cout << "\n--- " << currentOrg << " Employees ---\n";
        cout << left
            << setw(12) << "ID"
            << setw(22) << "Name"
            << setw(20) << "Post"
            << setw(12) << "Salary" << "\n";
        cout << string(66, '-') << "\n";

        string id, name, post, sal;
        int count = 0;
        cout << fixed << setprecision(2);

        while (getline(in, id, '|') && getline(in, name, '|') &&
            getline(in, post, '|') && getline(in, sal)) {
            try {
                double salVal = parseSalary(trim(sal));
                cout << left
                    << setw(12) << id
                    << setw(22) << name
                    << setw(20) << post
                    << "$" << salVal << "\n";
                count++;
            }
            catch (...) {
                cout << left
                    << setw(12) << id
                    << setw(22) << name
                    << setw(20) << post
                    << "[Invalid Salary]\n";
                count++;
            }
        }
        if (count == 0) cout << "No employees found.\n";
    }

    // Case-insensitive substring search across all attributes
    void searchEmployee() const {
        if (employees.empty()) throw EMSException("No employee records to search.");

        string query = toLower(getInput("Enter ID, Name, Post, or Salary keyword to search: "));
        int matches = 0;

        for (const Employee* e : employees) {
            string idLow = toLower(e->getId());
            string nameLow = toLower(e->getName());
            string postLow = toLower(e->getPost());
            string salStr = to_string(e->getSalary());

            if (idLow.find(query) != string::npos ||
                nameLow.find(query) != string::npos ||
                postLow.find(query) != string::npos ||
                salStr.find(query) != string::npos) {
                const Person* p = e; // Polymorphism
                p->display();
                matches++;
            }
        }

        if (matches == 0) throw EMSException("No matching employee found.");
        cout << matches << " match(es) found.\n";
    }

    // Numbered attribute selection with current record preview
    void modifyEmployee() {
        auto it = findById(getInput("Enter ID to modify: "));
        if (it == employees.end()) throw EMSException("Employee not found.");

        cout << "\nCurrent details:\n";
        const Person* p = *it; // Polymorphism
        p->display();

        cout << "\nSelect attribute to modify:\n"
            << "1. Name\n"
            << "2. Post\n"
            << "3. Salary\n";
        string choice = getInput("Choice (1-3): ");

        if (choice == "1") {
            (*it)->setName(getInput("New Name: "));
        }
        else if (choice == "2") {
            (*it)->setPost(getInput("New Post: "));
        }
        else if (choice == "3") {
            (*it)->setSalary(parseSalary(getInput("New Salary: ")));
        }
        else {
            throw EMSException("Invalid choice. Enter 1, 2, or 3.");
        }

        saveEmployees(false);
        cout << "Employee updated.\n";
    }

    void deleteEmployee() {
        auto it = findById(getInput("Enter ID to delete: "));
        if (it == employees.end()) throw EMSException("Employee not found.");
        delete* it;
        employees.erase(it);
        saveEmployees(false);
        cout << "Employee deleted.\n";
    }

    void mainMenu() {
        const string menu[6] = {
            "1. Add Employee Details",
            "2. Display All Employee Details",
            "3. Search Employee Details",
            "4. Modify Employee",
            "5. Delete Employee",
            "6. Logout"
        };

        while (true) {
            cout << "\n=== EMPLOYEE MANAGEMENT SYSTEM (" << currentOrg << ") ===\n";
            for (int i = 0; i < 6; i++) cout << menu[i] << "\n";

            string ch;
            cout << "Choice: ";
            getline(cin, ch);
            ch = trim(ch);

            try {
                if (ch == "1") addEmployee();
                else if (ch == "2") displayAllFromFile();
                else if (ch == "3") searchEmployee();
                else if (ch == "4") modifyEmployee();
                else if (ch == "5") deleteEmployee();
                else if (ch == "6") { clearMemory(); break; }
                else throw EMSException("Enter a number from 1 to 6.");
            }
            catch (const EMSException& e) {
                cout << "[Error] " << e.what() << "\n";
            }
        }
    }
};

int main(int argc, char* argv[]) {
    EmployeeManager ems(argv[0]);

    while (true) {
        cout << "\n=== EMPLOYEE MANAGEMENT SYSTEM ===\n"
            << "1. Sign In\n2. Register\n3. Exit\nChoice: ";
        string ch;
        getline(cin, ch);

        size_t start = ch.find_first_not_of(" \t\r\n");
        ch = (start == string::npos) ? "" : ch.substr(start, ch.find_last_not_of(" \t\r\n") - start + 1);

        try {
            if (ch == "1" && ems.signIn()) ems.mainMenu();
            else if (ch == "2") ems.registerUser();
            else if (ch == "3") break;
            else throw EMSException("Enter number from 1 to 3.");
        }
        catch (const EMSException& e) {
            cout << "[Error] " << e.what() << "\n";
        }
    }
    return 0;
}