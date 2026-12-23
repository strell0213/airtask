-- AirTask SQLite schema fixture.
-- Production code only opens the database; schema creation and migrations are
-- kept here for tests and for preparing a fresh development database.

CREATE TABLE IF NOT EXISTS telegram_users (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    chat_id INTEGER UNIQUE NOT NULL,
    username TEXT,
    first_name TEXT,
    auth_date DATETIME DEFAULT CURRENT_TIMESTAMP
);

CREATE TABLE IF NOT EXISTS telegram_users_categories (
    IDTUC INTEGER PRIMARY KEY AUTOINCREMENT,
    IDTgUsers INTEGER NOT NULL,
    IDCategory INTEGER NOT NULL,
    Active BOOLEAN DEFAULT 1
);

-- Apply these statements to a legacy tasks table that predates repeat support.
ALTER TABLE tasks ADD COLUMN repeat_type INTEGER DEFAULT 0;
ALTER TABLE tasks ADD COLUMN repeat_value TEXT DEFAULT '';
ALTER TABLE tasks ADD COLUMN last_notified DATETIME DEFAULT NULL;
