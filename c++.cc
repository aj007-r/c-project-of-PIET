#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <memory>
#include <stdexcept>
#include <cstdlib>
#include <cstdio>

using namespace std;

struct Date {
    int d, m, y;
    Date(int dd=1, int mm=1, int yy=2025) : d(dd), m(mm), y(yy) {}
    string toString() const {
        char buf[20];
        sprintf(buf, "%02d-%02d-%04d", d, m, y);
        return string(buf);
    }
};

class BookingException : public runtime_error {
public:
    BookingException(const string &msg) : runtime_error(msg) {}
};
class PaymentException : public runtime_error {
public:
    PaymentException(const string &msg) : runtime_error(msg) {}
};

class Room {
    int roomNo;
    string type;
    double price;
    bool available;
public:
    Room(): roomNo(0), type("NA"), price(0.0), available(true) {}
    Room(int no, const string &t, double p, bool av=true)
        : roomNo(no), type(t), price(p), available(av) {}
    int getNo() const { return roomNo; }
    double getPrice() const { return price; }
    bool isAvailable() const { return available; }
    void setAvailable(bool v) { available = v; }
    string info() const {
        stringstream ss;
        ss << "Room " << roomNo << " [" << type << "] " << price << "/night - "
           << (available ? "Available":"Booked");
        return ss.str();
    }
    friend ostream& operator<<(ostream &os, const Room &r) {
        os << r.roomNo << "|" << r.type << "|" << r.price << "|" << (r.available?1:0);
        return os;
    }
};

class Customer {
    string name, mobile, email;
public:
    Customer() {}
    Customer(const string &n, const string &m, const string &e) : name(n), mobile(m), email(e) {}
    string getName() const { return name; }
    string getMobile() const { return mobile; }
    string getEmail() const { return email; }
};

class Booking {
    int id;
    Customer cust;
    Room room;
    Date inDate, outDate;
    double amount;
    bool paid;
    static int counter;
public:
    Booking() : id(0), cust(), room(), inDate(), outDate(), amount(0), paid(false) {}
    Booking(int id_, const Customer &c, const Room &r, const Date &inD, const Date &outD)
        : id(id_), cust(c), room(r), inDate(inD), outDate(outD), paid(false) {
        amount = computeAmount();
        ++counter;
    }
    int getId() const { return id; }
    double getAmount() const { return amount; }
    bool isPaid() const { return paid; }
    const Room& getRoom() const { return room; }
    void setPaid(bool v) { paid = v; }
    int nights() const {
        int days = (outDate.y - inDate.y) * 365 + (outDate.m - inDate.m) * 30 + (outDate.d - inDate.d);
        return (days>0?days:1);
    }
    double computeAmount() const { return room.getPrice() * nights(); }
    static int totalBookings() { return counter; }
    void show() const {
        cout << "Booking ID: " << id << "\nCustomer: " << cust.getName()
             << "\nRoom: " << room.getNo() << "  Dates: " << inDate.toString()
             << " -> " << outDate.toString()
             << "\nNights: " << nights() << "  Amount: " << amount
             << "  Paid: " << (paid? "Yes":"No") << "\n";
    }
    string serialize() const {
        stringstream ss;
        ss << id << "|" << cust.getName() << "|" << cust.getMobile() << "|"
           << room.getNo() << "|" << room.getPrice() << "|" << inDate.toString()
           << "|" << outDate.toString() << "|" << amount << "|" << (paid?1:0);
        return ss.str();
    }
};
int Booking::counter = 0;

class Payment {
public:
    virtual ~Payment() {}
    virtual bool process(double amount) = 0;
};
class CardPayment : public Payment {
    string cardNo;
public:
    CardPayment(const string &c) : cardNo(c) {}
    bool process(double amount) override {
        if(cardNo.size() < 8) throw PaymentException("Invalid card");
        cout << "Card paid: ₹" << amount << " using " << cardNo << "\n";
        return true;
    }
};
class UPIPayment : public Payment {
    string vpa;
public:
    UPIPayment(const string &v) : vpa(v) {}
    bool process(double amount) override {
        if(vpa.find('@') == string::npos) throw PaymentException("Invalid UPI");
        cout << "UPI paid: ₹" << amount << " using " << vpa << "\n";
        return true;
    }
};

const string ROOMS_FILE = "rooms_demo.txt";
const string BOOKINGS_FILE = "bookings_demo.txt";

static vector<string> splitPipe(const string &line) {
    vector<string> parts;
    stringstream ss(line);
    string item;
    while(getline(ss, item, '|')) parts.push_back(item);
    return parts;
}
void saveRooms(const vector<Room> &rooms) {
    ofstream ofs(ROOMS_FILE);
    for(const auto &r : rooms) ofs << r << "\n";
}
vector<Room> loadRooms() {
    vector<Room> rooms;
    ifstream ifs(ROOMS_FILE);
    if(!ifs.is_open()) {
        for(int i=101;i<=110;i++) rooms.push_back(Room(i,"Single",800.0));
        for(int i=201;i<=210;i++) rooms.push_back(Room(i,"Double",1200.0));
        for(int i=301;i<=306;i++) rooms.push_back(Room(i,"Suite",3000.0));
        return rooms;
    }
    string line;
    while(getline(ifs, line)) {
        if(line.empty()) continue;
        auto parts = splitPipe(line);
        if(parts.size() < 4) continue;
        int no = atoi(parts[0].c_str());
        string type = parts[1];
        double price = atof(parts[2].c_str());
        bool avail = (parts[3] == "1" || parts[3] == "true");
        rooms.emplace_back(no, type, price, avail);
    }
    return rooms;
}
void saveBookings(const vector<unique_ptr<Booking>> &bookings) {
    ofstream ofs(BOOKINGS_FILE);
    for(const auto &b : bookings) ofs << b->serialize() << "\n";
}

int genId() {
    static int x = 500;
    return ++x;
}
Room* findRoomByNo(vector<Room> &rooms, int no) {
    for(auto &r : rooms) if(r.getNo() == no) return &r;
    return nullptr;
}

int main() {
    cout << "Simple Hotel Booking System - with Cancel Option\n";
    vector<Room> rooms = loadRooms();
    vector<unique_ptr<Booking>> bookings;
    bool run = true;

    while(run) {
        cout << "\nMenu:\n";
        cout << "1) Show rooms\n2) Book room\n3) List bookings\n4) Pay booking\n5) Cancel booking\n6) Save & Exit\nChoose: ";
        int ch; if(!(cin >> ch)) { cin.clear(); cin.ignore(1000,'\n'); continue; }
        cin.ignore(1000,'\n');

        try {
            if(ch == 1) {
                for(const auto &r : rooms) cout << r.info() << "\n";
            }
            else if(ch == 2) {
                string name,mob,email;
                cout << "Name: "; getline(cin, name);
                cout << "Mobile: "; getline(cin, mob);
                cout << "Email: "; getline(cin, email);
                int rno; cout << "Room no: "; cin >> rno; cin.ignore(1000,'\n');
                Room* rr = findRoomByNo(rooms, rno);
                if(!rr) { cout << "Room not found\n"; continue; }
                if(!rr->isAvailable()) { cout << "Already booked\n"; continue; }
                int d1,m1,y1,d2,m2,y2;
                cout << "Check-in d m y: "; cin >> d1 >> m1 >> y1;
                cout << "Check-out d m y: "; cin >> d2 >> m2 >> y2; cin.ignore(1000,'\n');
                Date in(d1,m1,y1), out(d2,m2,y2);
                if((out.y<in.y)||(out.y==in.y && out.m<in.m)||(out.y==in.y&&out.m==in.m&&out.d<=in.d))
                    throw BookingException("Invalid dates");

                int id = genId();
                auto bk = make_unique<Booking>(id, Customer(name,mob,email), *rr, in, out);
                rr->setAvailable(false);
                cout << "Booked ID: " << id << " Amount: ₹" << bk->getAmount() << "\n";
                bookings.push_back(move(bk));
            }
            else if(ch == 3) {
                if(bookings.empty()) cout << "No bookings\n";
                for(const auto &b : bookings) b->show();
                cout << "Total bookings: " << Booking::totalBookings() << "\n";
            }
            else if(ch == 4) {
                int id; cout << "Booking ID: "; cin >> id; cin.ignore(1000,'\n');
                Booking* found = nullptr;
                for(auto &b : bookings) if(b->getId() == id) found = b.get();
                if(!found) { cout << "Not found\n"; continue; }
                if(found->isPaid()) { cout << "Already paid\n"; continue; }
                cout << "Method 1) Card  2) UPI : "; int m; cin >> m; cin.ignore(1000,'\n');
                if(m==1) {
                    string card; cout << "Card no: "; getline(cin, card);
                    CardPayment p(card);
                    if(p.process(found->getAmount())) found->setPaid(true);
                } else {
                    string vpa; cout << "UPI: "; getline(cin, vpa);
                    UPIPayment p(vpa);
                    if(p.process(found->getAmount())) found->setPaid(true);
                }
            }
            else if(ch == 5) {
                int id; cout << "Booking ID to cancel: "; cin >> id; cin.ignore(1000,'\n');
                auto it = bookings.begin();
                for(; it!=bookings.end(); ++it) if((*it)->getId()==id) break;
                if(it == bookings.end()) { cout << "Booking not found\n"; continue; }
                Booking* b = it->get();
                Room* r = findRoomByNo(rooms, b->getRoom().getNo());
                if(b->isPaid()) {
                    double deduction = b->getAmount() * 0.05;
                    double refund = b->getAmount() - deduction;
                    cout << "Booking was paid. 5% (₹" << deduction << ") deducted.\n";
                    cout << "Refund processed: ₹" << refund << "\n";
                } else {
                    cout << "Booking not paid. ₹500 cancellation charge required.\n";
                }
                if(r) r->setAvailable(true);
                bookings.erase(it);
                cout << "Booking cancelled successfully.\n";
            }
            else if(ch == 6) {
                saveRooms(rooms);
                saveBookings(bookings);
                cout << "Saved. Exiting.\n";
                run = false;
            }
            else cout << "Invalid choice\n";
        }
        catch(const exception &e) {
            cout << "Error: " << e.what() << "\n";
        }
    }
    return 0;
}
