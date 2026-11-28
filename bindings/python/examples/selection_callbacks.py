"""Review a deployment. Pass a font path to open an SDL window."""
import sys

import cui_bridge as cui


def deployment_review(app):
    if not app.supports_selection_change_callbacks():
        raise RuntimeError("The deployment review needs V1 selection notifications.")

    staging = cui.item("staging", "Staging")
    production = cui.item("production", "Production")
    region = cui.radio_group("environment").children(staging, production).select(staging)
    canary = cui.item("canary", "Canary")
    rolling = cui.item("rolling", "Rolling")
    rollout = cui.select("rollout", "Choose rollout").children(canary, rolling).select(canary)
    review = cui.item("review", "Review")
    deploy = cui.item("deploy", "Deploy")
    stage = cui.stepper("workflow").children(review, deploy).select(review)
    preview = cui.label("Staging · Canary · Review")
    choices = {region: "Staging", rollout: "Canary", stage: "Review"}
    names = {
        staging: "Staging", production: "Production",
        canary: "Canary", rolling: "Rolling",
        review: "Review", deploy: "Deploy",
    }

    def update(event: cui.SelectionChangeNotificationV1):
        choices[event.node] = names.get(event.selected_node, "Unavailable")
        preview.label(" · ".join(choices.values()))

    for owner in choices:
        owner.on_selection_change(update)

    app.mount(cui.column("deployment").gap(10).children(
        cui.label("Deployment review"), cui.label("Environment"), region,
        cui.label("Rollout strategy"), rollout, cui.label("Workflow"), stage, preview,
    ))
    return rollout, stage, production, rolling, choices, preview


def click(app, bounds):
    x, y, width, height = bounds
    app.queue_pointer("down", x + width / 2, y + height / 2)
    app.queue_pointer("up", x + width / 2, y + height / 2)
    app.step()


def main():
    font = sys.argv[1] if len(sys.argv) > 1 else None
    with cui.App(title="Deployment review", backend="sdl" if font else "none",
                 font_path=font, width=560, height=420) as app:
        rollout, stage, production, rolling, choices, preview = deployment_review(app)
        if font:
            app.run()
            return
        app.step()
        click(app, app.bounds(production))
        click(app, app.bounds(rollout))
        click(app, app.bounds(rolling))
        click(app, app.numeric_part_bounds(stage, 2))
        assert app.dispatch() == 3
        assert list(choices.values()) == ["Production", "Rolling", "Deploy"]
        app.step()
        assert app.bounds(preview)[2] > 0
        print("Deployment review updated")


if __name__ == "__main__":
    main()
