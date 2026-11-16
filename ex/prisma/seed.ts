import { PrismaClient } from "@prisma/client";

const prisma = new PrismaClient();

async function main() {
  const alice = await prisma.contact.upsert({
    where: { id: "c_alice" },
    update: {},
    create: {
      id: "c_alice",
      type: "PERSON",
      displayName: "Alice Demo",
      notes: "Seed contact",
      emails: { create: [{ id: "e_alice", address: "alice@example.com", primary: true }] },
      phones: { create: [{ id: "p_alice", number: "+1-555-0100", primary: true }] },
    },
  });
  const tag = await prisma.tag.upsert({
    where: { name: "vip" },
    update: {},
    create: { id: "t_vip", name: "vip" },
  });
  await prisma.contactTag.upsert({
    where: { contactId_tagId: { contactId: alice.id, tagId: tag.id } },
    update: {},
    create: { contactId: alice.id, tagId: tag.id },
  });
  console.log("seeded", alice.displayName, tag.name);
}

main()
  .catch((e) => {
    console.error(e);
    process.exit(1);
  })
  .finally(() => prisma.$disconnect());
