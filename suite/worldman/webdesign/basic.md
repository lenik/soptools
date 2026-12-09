# Design and Implement a High-Fidelity Website Based on the PRD

## 1. Objective

Read and thoroughly understand the provided PRD, then design and implement a complete, high-fidelity, interactive website.

Approach this task as a senior product designer working in Figma, combined with an experienced frontend engineer capable of translating design decisions into production-quality interfaces.

The result should feel like a professionally designed, commercially viable product, not a developer-oriented prototype, generic admin dashboard, or collection of UI components.

## 2. Understand the Product

Before implementation, analyze the PRD to understand:

- Product positioning and value proposition
- Target audience and user characteristics
- User motivations and emotional expectations
- Core business entities and their relationships
- Information architecture
- Primary and secondary user journeys
- Functional requirements
- Business rules and interaction scenarios

Translate these requirements into a coherent product experience rather than mechanically mapping each requirement to a page or component.

Where the PRD does not specify visual or interaction details, make reasonable design decisions independently.

## 3. Visual Design Direction

Establish a distinctive visual identity that reflects the product's purpose, audience, and personality.

Define a consistent design system covering:

- Color palette and semantic colors
- Typography and visual hierarchy
- Spacing and layout rhythm
- Grid system
- Component shapes and corner radii
- Borders, shadows, and surface treatments
- Iconography and imagery
- Motion and micro-interactions
- Interactive and non-interactive states
- Responsive behavior

The visual design must be intentional, cohesive, and expressive.

Prefer a contemporary, light-themed, touch-friendly web experience unless the PRD specifies otherwise.

Avoid:

- Generic SaaS dashboard aesthetics
- Excessive cards and nested containers
- Unnecessary gradients and decorative elements
- Repetitive page layouts
- Excessive whitespace that reduces usability
- Unmotivated imitation of iOS interfaces
- Default component-library appearances
- Placeholder-looking content
- Obvious AI-generated design patterns

Do not treat the component library as the design language. Components are implementation primitives, not substitutes for product design.

## 4. Figma-Level Design Quality

Treat every page as a carefully composed, high-fidelity Figma design.

Pay particular attention to:

- Visual balance
- Composition and alignment
- Information density
- Content hierarchy
- Focal points
- Negative space
- Typography proportions
- Color relationships
- Content presentation
- Interaction affordances
- Emotional atmosphere

Each major page should have a clear purpose and a recognizable visual composition.

Use different layout patterns where appropriate instead of forcing every page into the same dashboard template.

The product should have its own visual character. A user should be able to distinguish it from other products even without seeing its logo.

## 5. Information Architecture and User Experience

Design the interface around the user's goals and meaningful business objects rather than database tables or backend architecture.

Ensure that:

- Primary actions are immediately discoverable.
- Related information and actions are naturally grouped.
- Navigation reflects the user's mental model.
- Frequently used operations require minimal effort.
- Progressive disclosure is used for complex functionality.
- Users always understand their current context.
- Important content receives appropriate visual prominence.
- Complex workflows remain manageable and intuitive.

Do not expose internal implementation complexity through the interface.

## 6. Complete Product Coverage

Implement all relevant pages, views, components, and interaction scenarios described in the PRD.

Include, where applicable:

- Landing and home pages
- Navigation systems
- Object lists and detail views
- Creation and editing workflows
- Search, filtering, and sorting
- Tabs and alternative views
- Dialogs, drawers, and contextual menus
- User profiles and preferences
- Notifications and activity
- Onboarding experiences
- Empty, loading, success, and error states
- Confirmation and destructive-action flows
- Responsive layouts

Do not omit important functionality simply because it is difficult to design or implement.

## 7. Realistic Content

Populate the interface with rich, realistic, domain-specific sample data.

Use meaningful names, descriptions, images, dates, statuses, relationships, and activities that demonstrate how the product would actually be used.

Sample content should:

- Reflect realistic user behavior.
- Demonstrate different business scenarios.
- Reveal the value of the product.
- Cover different object states and relationships.
- Remain consistent across pages.

Avoid Lorem Ipsum, generic placeholders, and meaningless statistics.

Use English for all user-facing interface copy unless otherwise specified.

## 8. Functional Interactivity

The website must be a working interactive application, not a static visual mockup.

Implement meaningful interactions for:

- Navigation
- Buttons and links
- Forms and validation
- Search and filtering
- Sorting and pagination
- Tabs and view switching
- Dropdowns and contextual menus
- Dialogs and drawers
- Object creation, editing, and deletion
- State transitions
- User feedback

All visible controls should perform their intended functions.

If backend services are unavailable, use realistic mock data and local state through a clearly defined data-access layer.

Do not allow the absence of a backend to compromise the completeness of the frontend experience.

## 9. Implementation Architecture

Respect the existing project structure, technology stack, and coding conventions.

If no frontend stack has been established, use:

- React
- TypeScript
- Vite
- Tailwind CSS
- Lucide icons
- Appropriate accessible UI primitives

Build a maintainable architecture with:

- Reusable components
- Shared design tokens
- Consistent styling conventions
- Domain-oriented modules
- Centralized routing
- Typed data models
- Clear separation between presentation, application logic, and data access

Avoid unnecessary dependencies and premature abstractions.

## 10. Responsive and Accessible Design

Design primarily for desktop web while ensuring a complete experience on tablets and mobile devices.

Support:

- Adaptive layouts
- Touch-friendly controls
- Appropriate interaction target sizes
- Keyboard navigation
- Visible focus states
- Accessible color contrast
- Semantic HTML
- Predictable interaction behavior

Responsive design should involve thoughtful layout adaptation rather than merely shrinking desktop components.

## 11. Design Review and Refinement

After implementation, launch the application and inspect the actual rendered pages.

Where browser automation or screenshot capabilities are available, use them to evaluate the interface at multiple viewport sizes.

Review:

- Visual composition
- Design consistency
- Typography
- Spacing and alignment
- Content density
- Responsiveness
- Interaction completeness
- Navigation clarity
- Functional correctness
- PRD coverage

Identify and correct weak visual compositions, inconsistent components, broken interactions, overflow issues, and generic-looking sections.

Iterate on the implementation as a product designer would iterate on a Figma design.

Do not stop simply because the application compiles successfully.

## 12. Execution Instructions

Work directly in the project.

- Read the PRD and relevant project documentation.
- Inspect the existing codebase before making changes.
- Establish the product's visual direction and information architecture.
- Implement the shared design system.
- Implement all required pages and interactions.
- Run and inspect the application.
- Refine the design and resolve implementation issues.
- Verify coverage against the PRD.

Do not merely provide design suggestions, implementation plans, code snippets, or wireframes.

Make the necessary decisions independently and implement the complete experience.

**The final deliverable is a polished, coherent, fully navigable, interactive website that achieves the visual quality of a professionally crafted Figma design.**

Prioritize product experience and design quality alongside functional completeness.

## **Optional: PRD-driven design with multiple passes**

For a complex product, I would append the following instruction to prevent Cursor from exhausting its design effort on the initial pages and treating the remaining pages as routine implementation.

## Design and Implementation Passes

Execute the work in five distinct passes:

**Pass 1 — Product Understanding**

Analyze the PRD, domain model, target audience, user journeys, and information architecture.

**Pass 2 — Creative Direction**

Establish a distinctive visual identity, design tokens, layout principles, typography, color system, and component language.

**Pass 3 — High-Fidelity Implementation**

Design and implement every major page with realistic content, intentional composition, and complete navigation.

**Pass 4 — Interaction Completion**

Implement all meaningful workflows, interactive controls, state transitions, and exceptional scenarios.

**Pass 5 — Visual Critique and Refinement**

Inspect the rendered application as a senior product designer. Identify generic layouts, visual weaknesses, inconsistent styling, usability problems, and incomplete experiences. Refine the implementation until it reaches a commercially presentable level of quality.

Each pass must build upon the previous one. Do not reduce design quality or functional coverage to accelerate completion.

## **The critical distinction**

The prompt deliberately distinguishes three different levels of output:

| Approach                                        | Typical result                                                               |
| ----------------------------------------------- | ---------------------------------------------------------------------------- |
| Implement the PRD                               | Functionally correct but generic website                                     |
| Design a beautiful website                      | Attractive pages with potentially incomplete functionality                   |
| Act as a product designer and frontend engineer | Coherent product experience with visual identity and functional completeness |

The most important instruction is:

**Do not treat the component library as the design language. Components are implementation primitives, not substitutes for product design.**

This is particularly important when Cursor uses Tailwind CSS and shadcn/ui, where otherwise very different products can converge on nearly identical visual compositions.

The prompt also incorporates your preference for light-themed, touch-friendly, object-centered web experiences rather than generic ERP dashboards or repetitive iOS-style interfaces. The specific visual identity, however, is left to the PRD and the product's target audience.
