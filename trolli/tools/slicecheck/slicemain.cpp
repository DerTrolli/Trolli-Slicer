// Test program, not the slicer: opens a project, slices plate 1 like the command line of the slicer does, writes the G-code.
#include "libslic3r/libslic3r.h"
#include "libslic3r/Model.hpp"
#include "libslic3r/Print.hpp"
#include "libslic3r/BuildVolume.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/Utils.hpp"
#include "libslic3r/Format/bbs_3mf.hpp"
#include "libslic3r/GCode/GCodeProcessor.hpp"
#include <iostream>
using namespace Slic3r;
int main(int argc,char**argv){
  try{
  set_logging_level(2); set_data_dir("/tmp/d"); set_resources_dir("/app/share/Snapmaker_Orca"); set_temporary_dir("/tmp");
  DynamicPrintConfig file; ConfigSubstitutionContext subst(ForwardCompatibilitySubstitutionRule::Enable); PlateDataPtrs plates; std::vector<Preset*> presets; bool bbl=false; Semver ver;
  Model model=Model::read_from_file(argv[1],&file,&subst,LoadStrategy::LoadModel|LoadStrategy::LoadConfig|LoadStrategy::AddDefaultInstances|LoadStrategy::LoadAuxiliary,&plates,&presets,&bbl,&ver,nullptr,nullptr,nullptr,1);
  DynamicPrintConfig config; config.apply(FullPrintConfig::defaults()); config.apply(file,true);
  BuildVolume bv(config.option<ConfigOptionPoints>("printable_area")->values,config.opt_float("printable_height"));
  std::cout<<"objects "<<model.objects.size()<<", inside "<<model.update_print_volume_state(bv)<<"\n";
  Print print; print.set_plate_index(0); print.set_plate_origin(Vec3d::Zero()); print.is_BBL_printer()=false;
  print.set_status_callback([](const PrintBase::SlicingStatus&){});
  print.apply(model,config); StringObjectException w; auto err=print.validate(&w); if(!err.string.empty()){std::cout<<"validate: "<<err.string<<"\n";return 2;}
  print.process(); GCodeProcessorResult r; std::cout<<"written "<<print.export_gcode(argv[2],&r,nullptr)<<"\n";
  }catch(const std::exception&e){std::cout<<"exception: "<<e.what()<<"\n";return 3;}
  std::cout.flush(); _exit(0);
}
