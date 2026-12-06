from setuptools import setup

setup(
    name="3DArtmaker-EEPROM-Renkforce",
    version="1.1.1",
    description="3DArtmaker EEPROM Renkforce: Renkforce-Einstellungen der Marlin-RFxxxx-Firmware in OctoPrint",
    author="Dennis Rupprecht",
    url="https://github.com/Dennis02121978/Marlin-RFxxxx",
    license="GPLv3",
    packages=["octoprint_artmaker_eeprom_renkforce"],
    include_package_data=True,
    package_data={"octoprint_artmaker_eeprom_renkforce": ["templates/*.jinja2", "static/js/*.js", "static/css/*.css"]},
    python_requires=">=3.7,<4",
    zip_safe=False,
    entry_points={"octoprint.plugin": ["artmaker_eeprom_renkforce = octoprint_artmaker_eeprom_renkforce"]},
)
