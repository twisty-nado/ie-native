"""Declare OS awareness without changing private COM declarations or privileges."""
import xml.etree.ElementTree as ET

def add_native_controls(assembly):
    ns='urn:schemas-microsoft-com:asm.v1'
    if any(e.get('name')=='Microsoft.Windows.Common-Controls' for e in assembly.iter('{'+ns+'}assemblyIdentity')):return
    dependency=ET.SubElement(assembly,'{'+ns+'}dependency')
    dependent=ET.SubElement(dependency,'{'+ns+'}dependentAssembly')
    # This dependency is present in the original IE7 IEFRAME manifest #123.
    ET.SubElement(dependent,'{'+ns+'}assemblyIdentity',type='win32',name='Microsoft.Windows.Common-Controls',version='6.0.0.0',processorArchitecture='*',publicKeyToken='6595b64144ccf1df',language='*')

def add_awareness(assembly):
    ns='urn:schemas-microsoft-com:compatibility.v1'
    compatibility=assembly.find('{'+ns+'}compatibility')
    if compatibility is None:compatibility=ET.SubElement(assembly,'{'+ns+'}compatibility')
    application=compatibility.find('{'+ns+'}application')
    if application is None:application=ET.SubElement(compatibility,'{'+ns+'}application')
    existing={element.get('Id','').upper() for element in application}
    # Vista, Windows 7, Windows 8, Windows 8.1 and Windows 10.
    for guid in ('{e2011457-1546-43c5-a5fe-008deee3d3f0}','{35138b9a-5d96-4fbd-8e2d-a2440225f93a}','{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}','{1f676c76-80e1-4239-95bb-83d0f6d0da78}','{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}'):
        if guid.upper() not in existing:ET.SubElement(application,'{'+ns+'}supportedOS',Id=guid)
