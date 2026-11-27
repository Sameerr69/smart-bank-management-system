# SmartBank - Bank Management System (BCA project)

An educational banking management dashboard. The backend is written in **C++17**, data is
stored in **CSV files**, and the frontend is plain **HTML / CSS / JavaScript** served by the
same C++ program. No database, no paid services, no external APIs.

> This is a college prototype, not real banking software. It does not connect to any payment
> network and it has no login or encryption.

## Features

- **Accounts** - create with an auto-generated number (`SB1001`, `SB1002`, ...), validate name,
  phone and email, search by name / number / phone / email, view details, update details.
- **Deposit and withdraw** - validation and insufficient-balance protection.
- **Transfer** - two history rows (`TRANSFER_OUT` / `TRANSFER_IN`), same timestamp, atomic
  balance update.
- **Transaction history** - newest first, search and filter by type, account and month,
  CSV export from the browser.
- **Analytics** - total accounts, total deposits and withdrawals, total balance, average and
  highest transaction, most active account, last six months cash flow, transaction mix,
  top accounts by balance.
- **Dashboard** - sidebar navigation, KPI cards, cash-flow chart, recent transactions,
  balance overview, quick actions, responsive layout.

## Folder structure

```
SmartBank/
  main.cpp          starts the HTTP server, defines routes, converts exceptions to JSON
  Account.h/.cpp    one bank account (data + CSV/JSON conversion)
  Transaction.h/.cpp one history row
  Bank.h/.cpp       all banking rules: validation, accounts, operations, history, analytics
  FileManager.h/.cpp the only class that reads and writes CSV files
  httplib.h         single-file HTTP server library (MIT licence, not edited)
  frontend/
    index.html      dashboard shell (sidebar, top bar, page containers)
    style.css       navy / white / light grey design, responsive
    script.js       API calls, views, charts, modals, demo-mode fallback
  data/
    accounts.csv
    transactions.csv
```

## How the integration works

```
Browser (fetch)  --HTTP/JSON-->  main.cpp  -->  Bank  -->  FileManager  -->  data/*.csv
```

- `httplib.h` runs a small HTTP server on `127.0.0.1:8080`. Because the frontend and the API
  are served from the same origin, no extra integration layer or CORS setup is required
  (CORS headers are present so the page can also be opened from a Vite preview).
- Requests use form encoding (`application/x-www-form-urlencoded`), which httplib parses
  itself. Responses are JSON.
- `Bank` throws `std::invalid_argument` (bad input -> HTTP 400) or `std::out_of_range`
  (not found -> HTTP 404). `main.cpp` converts them into `{"success":false,"error":"..."}`.
- A mutex protects the in-memory data because the server handles requests on several threads.
- If writing a CSV fails, the in-memory change is rolled back, so the file stays the source of
  truth.

## API

| Method | Route | Purpose |
| --- | --- | --- |
| GET | `/api/health` | Backend check |
| GET | `/api/stats` | Number of accounts and transactions |
| POST | `/api/accounts` | Create (`name`, `phone`, `email`, `openingBalance`) |
| GET | `/api/accounts?q=` | List or search accounts |
| GET | `/api/accounts/SB1001` | One account |
| PUT | `/api/accounts/SB1001` | Update name, phone, email |
| POST | `/api/deposit` | `accountNumber`, `amount` |
| POST | `/api/withdraw` | `accountNumber`, `amount` |
| POST | `/api/transfer` | `fromAccount`, `toAccount`, `amount` |
| GET | `/api/transactions` | Optional `account`, `type`, `q` filters |
| GET | `/api/analytics` | Dashboard analytics |

## Build and run (Windows 11)

Requirements: MinGW-w64 g++ (MSYS2) with C++17, or Visual Studio's MSVC. VS Code is optional.

```bat
cd SmartBank

:: MinGW-w64
g++ -std=c++17 -Wall -pthread main.cpp Account.cpp Transaction.cpp Bank.cpp FileManager.cpp -o smartbank.exe -lws2_32

:: MSVC (Developer Command Prompt)
cl /std:c++17 /EHsc main.cpp Account.cpp Transaction.cpp Bank.cpp FileManager.cpp

smartbank.exe
```

Open <http://localhost:8080>. Always run from the `SmartBank` folder because the program loads
`frontend/` and `data/` relatively. If port 8080 is busy, change `PORT` in `main.cpp`.

On first start the two CSV files are created with only their header row. New accounts and
transactions are written immediately, so stopping and restarting the program keeps the data.

## CSV formats

```
accounts.csv:     accountNumber,name,phone,email,balance,createdDate
transactions.csv: id,type,accountNumber,relatedAccount,amount,balanceAfter,date,time
```

## Validation rules

- **Name:** 2-50 characters, letters and spaces plus `. ' -`, at least two letters. This also
  prevents commas from breaking the CSV.
- **Phone:** exactly 10 digits, starts with 6-9, unique across accounts.
- **Email:** one `@`, a domain with a dot, allowed characters only.
- **Amount:** number, not negative, two decimals maximum, at most 1,00,00,000.
- **Withdraw / transfer:** blocked if the amount is greater than the available balance.
- Duplicate transactions, unknown accounts, same-account transfers and non-positive amounts
  are rejected by `Bank`, not only by the browser.

## Preview mode

`script.js` first asks `/api/health` whether the C++ backend is available. If it is, every
page uses the CSV data. If not (for example when the static frontend is opened without
compiling the backend), the dashboard switches to a clearly labelled **Preview data** mode and
uses sample data in `localStorage`, so the UI can still be demonstrated. The sample data can
be reset from the notice. Preview mode never writes to the CSV files.

## Tests performed

- g++ 12, `-std=c++17 -Wall -Wextra`: clean build, no warnings.
- Create / search / view / update accounts, and rejection of invalid names, phones, emails and
  amounts (HTTP 400) and unknown accounts (HTTP 404).
- Deposit and withdrawal, insufficient balance blocked, exact-balance withdrawal allowed.
- Transfer: both rows stored, same-account and over-balance transfers rejected.
- Transaction filters by type, account and text; analytics totals and monthly rows.
- Restart persistence: balances and history reload from the CSV files.
- The real `script.js` was executed in jsdom against the live server: create account, deposit,
  refused withdrawal, transfer, search, filters, analytics and CSV export path all worked.
- Preview mode was tested for seeding, operations, validation, charts and `localStorage`
  persistence.

## Hosted preview (optional)

The repository's Vite app (`src/App.tsx`) is only a wrapper for this same frontend. It imports
`frontend/index.html`, `frontend/style.css` and `frontend/script.js`, so the dashboard shown in
a static preview is the identical code, still in preview mode unless the C++ server is running.
The real project to submit and explain is the C++ folder described above.

## Notes for the viva

- `Bank` is the only class that makes banking decisions. `main.cpp` only translates HTTP and
  JSON. `FileManager` only does file I/O. Classes have one job each.
- Account numbers and transaction IDs are generated by scanning the existing highest value,
  so they remain unique after a restart.
- An opening balance above zero is recorded as the first deposit, which keeps the history
  consistent with the balance.
