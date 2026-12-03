-- stars content export (no users)
-- Generated 2026-12-03 09:51 UTC
PRAGMA foreign_keys = OFF;
BEGIN;
DELETE FROM source_categories;
DELETE FROM swh_cache;
DELETE FROM sources;
DELETE FROM categories;
INSERT INTO categories (slug, name, description, color) VALUES ('uncategorized', 'Uncategorized', 'Sources without a category', '');
COMMIT;
PRAGMA foreign_keys = ON;
