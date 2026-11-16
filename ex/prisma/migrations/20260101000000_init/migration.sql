-- CreateSchema
CREATE SCHEMA IF NOT EXISTS "demo";

-- CreateEnum
CREATE TYPE "demo"."ContactType" AS ENUM ('PERSON', 'ORG');

-- CreateTable
CREATE TABLE "demo"."contact" (
    "id" VARCHAR(30) NOT NULL,
    "type" "demo"."ContactType" NOT NULL,
    "display_name" VARCHAR(255) NOT NULL,
    "notes" TEXT,
    "created_at" TIMESTAMPTZ(6) NOT NULL DEFAULT CURRENT_TIMESTAMP,
    "updated_at" TIMESTAMPTZ(6) NOT NULL,
    "deleted_at" TIMESTAMPTZ(6),

    CONSTRAINT "contact_pkey" PRIMARY KEY ("id")
);

CREATE TABLE "demo"."contact_phone" (
    "id" VARCHAR(30) NOT NULL,
    "contact_id" VARCHAR(30) NOT NULL,
    "number" VARCHAR(64) NOT NULL,
    "primary" BOOLEAN NOT NULL DEFAULT false,
    "created_at" TIMESTAMPTZ(6) NOT NULL DEFAULT CURRENT_TIMESTAMP,

    CONSTRAINT "contact_phone_pkey" PRIMARY KEY ("id")
);

CREATE TABLE "demo"."contact_email" (
    "id" VARCHAR(30) NOT NULL,
    "contact_id" VARCHAR(30) NOT NULL,
    "address" VARCHAR(255) NOT NULL,
    "primary" BOOLEAN NOT NULL DEFAULT false,
    "created_at" TIMESTAMPTZ(6) NOT NULL DEFAULT CURRENT_TIMESTAMP,

    CONSTRAINT "contact_email_pkey" PRIMARY KEY ("id")
);

CREATE TABLE "demo"."tag" (
    "id" VARCHAR(30) NOT NULL,
    "name" VARCHAR(64) NOT NULL,
    "created_at" TIMESTAMPTZ(6) NOT NULL DEFAULT CURRENT_TIMESTAMP,

    CONSTRAINT "tag_pkey" PRIMARY KEY ("id")
);

CREATE TABLE "demo"."contact_tag" (
    "contact_id" VARCHAR(30) NOT NULL,
    "tag_id" VARCHAR(30) NOT NULL,

    CONSTRAINT "contact_tag_pkey" PRIMARY KEY ("contact_id","tag_id")
);

CREATE UNIQUE INDEX "tag_name_key" ON "demo"."tag"("name");
CREATE INDEX "contact_display_name_idx" ON "demo"."contact"("display_name");

ALTER TABLE "demo"."contact_phone" ADD CONSTRAINT "contact_phone_contact_id_fkey" FOREIGN KEY ("contact_id") REFERENCES "demo"."contact"("id") ON DELETE CASCADE ON UPDATE CASCADE;
ALTER TABLE "demo"."contact_email" ADD CONSTRAINT "contact_email_contact_id_fkey" FOREIGN KEY ("contact_id") REFERENCES "demo"."contact"("id") ON DELETE CASCADE ON UPDATE CASCADE;
ALTER TABLE "demo"."contact_tag" ADD CONSTRAINT "contact_tag_contact_id_fkey" FOREIGN KEY ("contact_id") REFERENCES "demo"."contact"("id") ON DELETE CASCADE ON UPDATE CASCADE;
ALTER TABLE "demo"."contact_tag" ADD CONSTRAINT "contact_tag_tag_id_fkey" FOREIGN KEY ("tag_id") REFERENCES "demo"."tag"("id") ON DELETE CASCADE ON UPDATE CASCADE;
