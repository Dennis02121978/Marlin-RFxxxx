from setuptools import setup

setup(
    name="OctoPrint-RFHeatmap",
    version="1.0.0",
    description="Heizbett-Matrix als Heatmap für Marlin-RFxxxx (Renkforce RF1000/RF2000)",
    author="Dennis Rupprecht",
    url="https://github.com/Dennis02121978/Marlin-RFxxxx",
    license="GPLv3",
    packages=["octoprint_rfheatmap"],
    include_package_data=True,
    package_data={"octoprint_rfheatmap": ["templates/*.jinja2", "static/js/*.js", "static/css/*.css"]},
    python_requires=">=3.7,<4",
    zip_safe=False,
    entry_points={"octoprint.plugin": ["rfheatmap = octoprint_rfheatmap"]},
)
