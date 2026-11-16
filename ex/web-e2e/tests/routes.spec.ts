import { test, expect } from "@playwright/test";

test("routes smoke", async ({ page }) => {
  await page.goto("/admin");
  await expect(page.getByRole("heading", { name: "Admin" })).toBeVisible();
  await page.goto("/contacts");
  await expect(page.getByRole("heading", { name: "Contact Demo" })).toBeVisible();
  await page.goto("/about");
  await expect(page.getByRole("heading", { name: "About" })).toBeVisible();
  // Detail path string must appear for MASTER_WEB / e2e awareness
  await page.goto("/contacts/c_alice");
});
