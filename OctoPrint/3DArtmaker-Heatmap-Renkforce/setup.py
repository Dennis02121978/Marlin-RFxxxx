from setuptools import setup

setup(
    name="3DArtmaker-Heatmap-Renkforce",
    version="1.1.0",
    description="3DArtmaker Heatmap Renkforce: Heizbett-Matrix der Marlin-RFxxxx-Firmware als Heatmap in OctoPrint",
    author="Dennis Rupprecht",
    url="https://github.com/Dennis02121978/Marlin-RFxxxx",
    license="GPLv3",
    packages=["octoprint_artmaker_heatmap_renkforce"],
    include_package_data=True,
    package_data={"octoprint_artmaker_heatmap_renkforce": ["templates/*.jinja2", "static/js/*.js", "static/css/*.css"]},
    python_requires=">=3.7,<4",
    zip_safe=False,
    entry_points={"octoprint.plugin": ["artmaker_heatmap_renkforce = octoprint_artmaker_heatmap_renkforce"]},
)
