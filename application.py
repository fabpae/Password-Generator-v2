App(
    appid="password_generator_v2",
    name="Password_generator_v2",
    apptype=FlipperAppType.EXTERNAL,
    entry_point="password_generator_app",
    requires=["gui"],
    stack_size=2 * 1024,
    fap_category="Tools",
    fap_icon="password_generator_v2_icon.png",
)
